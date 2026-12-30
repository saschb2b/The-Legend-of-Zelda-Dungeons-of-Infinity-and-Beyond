#include "sound/vorbis_stream.h"

#include <algorithm>
#include <cstring>
#include <utility>

#define STB_VORBIS_HEADER_ONLY
#include "third_party/stb_vorbis.c"

namespace beyond {

namespace {

// An Ogg page without pieces, with its checksum. stb_vorbis only looks at the checksum when it searches for a page,
// so the same beginning also serves for pages with a packet. The number of the stream, 1, has no meaning, but it makes a
// checksum below 2^31, for which stb_vorbis does not need a shift that C leaves undefined.
constexpr uint8_t kEmptyPage[27] = {'O', 'g', 'g', 'S', 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
                                    1,   0,   0,   0,   0, 0, 0, 0, 0x14, 0xf3, 0x05, 0x76, 0};

constexpr int64_t kNear = 8192;       // frames ahead that are reached by decoding on. Beyond that it looks for the page
constexpr int64_t kAtOnce = 3072;     // frames to decode in one call on the way there, a few milliseconds on a handheld
constexpr int64_t kMostLost = 2048;   // frames that can be missing behind the place where decoding begins, see jump()

}  // namespace

std::unique_ptr<VorbisStream> VorbisStream::make(const VorbisFile& file, bool local) {
    std::unique_ptr<VorbisStream> stream(new VorbisStream);
    constexpr int kBudget = 2 * 1024 * 1024;
    if (local) stream->storage_.reset(new char[kBudget]);
    const stb_vorbis_alloc budget{stream->storage_.get(), kBudget};
    int used = 0, error = 0;
    stream->decoder_ = stb_vorbis_open_pushdata(file.bytes.data, int(file.sound), &used, &error, local ? &budget : nullptr);
    if (!stream->decoder_) return nullptr;
    stream->reset();
    return stream;
}

VorbisStream::~VorbisStream() {
    if (decoder_) stb_vorbis_close(decoder_);
}

void VorbisStream::play(const VorbisFile& file) {
    file_ = &file;
    begin_ = end_ = round_end_ = goal_ = 0;
    memset(kept_, 0, sizeof kept_);
}

bool VorbisStream::prepare_music() {
    const int64_t intro = file_->intro;
    if (intro) {
        // The packet immediately before the loop supplies the overlap. Save a cursor before
        // that packet and the exact offset into the following one, even for a cut mid-block.
        OggPackets previous;
        jump(intro, &previous);
        if (begin_ > intro) return false;
        for (;;) {
            OggPackets current = packets_;
            size_t size = 0;
            if (!packets_.next(page_ + kBefore, size)) return false;
            const int count = decode(size);
            if (begin_ + count > intro) {
                repeat_ = previous;
                skip_ = int(intro - begin_);
                break;
            }
            begin_ += count;
            previous = current;
        }
        play(*file_);
    }
    return find(0) && ready_;
}

bool VorbisStream::find(int64_t frame) {
    if (frame < begin_ - kKept || frame > std::max(end_, goal_) + kNear) jump(frame);
    const int64_t most = end_ + kAtOnce;
    while (end_ <= frame && end_ < most) go_on();
    return end_ > frame;
}

void VorbisStream::read(int64_t first, int count, float* const* rows) {
    for (int done = 0; done < count;) {
        const int64_t frame = first + done;
        if (frame >= end_) {
            go_on();
            continue;
        }
        const int here = int(std::min<int64_t>(count - done, end_ - frame));
        const int old = int(std::clamp<int64_t>(begin_ - frame, 0, here));
        for (int c = 0; c < file_->channels; c++) {
            float* row = rows[c] + done;
            for (int i = 0; i < old; i++) row[i] = at(c, frame + i);
            if (ready_) memcpy(row + old, ready_[c] + (frame + old - begin_), size_t(here - old) * sizeof(float));
            else std::fill(row + old, row + here, 0.0f);
        }
        done += here;
    }
}

// A frame from begin_ - kKept to end_.
float VorbisStream::at(int channel, int64_t frame) const {
    if (frame < begin_) return kept_[channel][frame - begin_ + kKept];
    return ready_ ? ready_[channel][frame - begin_] : 0;
}

// Decodes until there are frames after end_, in the next round if this one is over.
void VorbisStream::go_on() {
    float last[2][kKept] = {};
    for (int c = 0; c < file_->channels; c++)
        for (int i = 0; i < kKept; i++) last[c][i] = at(c, end_ - kKept + i);
    memcpy(kept_, last, sizeof kept_);

    begin_ = end_;
    if (begin_ == round_end_) {
        const bool repeat = begin_ && file_->intro;
        round_end_ += file_->frames - (repeat ? file_->intro : 0);
        start(file_->sound);
        if (repeat) {
            packets_ = repeat_;
            size_t size = 0;
            if (packets_.next(page_ + kBefore, size)) decode(size);
            const int count = packets_.next(page_ + kBefore, size) ? decode(size) : 0;
            if (count <= skip_) {
                ready_ = nullptr;
                end_ = round_end_;
                return;
            }
            for (int c = 0; c < file_->channels; ++c) loop_rows_[c] = ready_[c] + skip_;
            ready_ = loop_rows_;
            end_ = std::min(begin_ + count - skip_, round_end_);
            return;
        }
    }
    while (end_ == begin_) {
        size_t size = 0;
        if (!packets_.next(page_ + kBefore, size)) {  // the file is shorter than it says: silence for the rest
            ready_ = nullptr;
            end_ = round_end_;
            return;
        }
        end_ = std::min(begin_ + decode(size), round_end_);  // the last packet has more frames than the file
    }
}

// Goes to a packet before `frame`, from where reading on leads to it.
void VorbisStream::jump(int64_t frame, OggPackets* previous) {
    goal_ = frame;
    const int64_t place = file_->position(frame);
    const int64_t round = frame - place;
    OggPage page, before;  // the last page that ends far enough before the place
    for (size_t at = file_->sound; page.read(file_->bytes, at) && page.position + kMostLost <= place; at = page.end)
        if (page.position >= 0 && !page.goes_on) before = page;

    memset(kept_, 0, sizeof kept_);
    round_end_ = round + file_->frames;
    start(before.end ? before.begin : file_->sound);
    // Decoding begins with the last packet in that page. It gives no frames by itself, but the next packet needs it. If a
    // short block follows a long one, some frames are lost, and the next packet begins a little behind the page's position.
    size_t size = 0;
    for (int i = before.packets(file_->bytes); i > 0; i--) {
        if (previous && i == 1) *previous = packets_;
        packets_.next(page_ + kBefore, size);
    }
    decode(size, before.position);
    const int64_t next = size ? stb_vorbis_get_sample_offset64(decoder_) : 0;  // -1 if the packet is damaged
    begin_ = end_ = round + std::max(next, before.position);
}

// Continues with the first packet that begins in the page at `place`.
void VorbisStream::start(size_t place) {
    packets_.start(file_->bytes, place);
    // stb_vorbis mixes the end of the last packet into the next one, whatever was before. The end of a long packet would
    // reach into the second half of a short one, which is still needed. After a short packet of silence that cannot happen.
    memset(page_ + kBefore, 0, 4);
    decode(4);
    continues_ = false;
}

// Decodes the packet at page_ + kBefore into ready_. Returns the number of frames. If it does not continue the last packet,
// these are none, because the first half of a packet only makes sense together with the second half of the one before.
// `position` is that of its page, if this is the last packet there and somebody wants to know it from stb_vorbis.
int VorbisStream::decode(size_t size, int64_t position) {
    if (size == 0) return 0;
    const size_t pieces = size / 255 + 1;
    uint8_t* page = page_ + kBefore - pieces - kPageHeader;
    memcpy(page, kEmptyPage, kPageHeader - 1);
    memcpy(page + 6, &position, sizeof position);
    page[kPageHeader - 1] = uint8_t(pieces);
    memset(page + kPageHeader, 255, pieces - 1);
    page[kPageHeader + pieces - 1] = uint8_t(size % 255);

    const int length = int(kPageHeader + pieces + size);
    const bool continues = std::exchange(continues_, true);
    int frames = 0;
    const int used = stb_vorbis_decode_frame_pushdata(decoder_, page, length, nullptr, &ready_, &frames);
    if (used == length) return continues ? frames : 0;
    reset();  // the packet is damaged
    return 0;
}

// Brings the decoder back in order. In a stream that plays this only happens if its file is damaged, which is good, because
// stb_vorbis has a global table for checksums here, and writes it anew, with the same values, whenever a stream is made.
void VorbisStream::reset() {
    stb_vorbis_flush_pushdata(decoder_);
    // Now it searches for a page with a right checksum, and wants to see a few bytes behind it.
    uint8_t page[kPageHeader + 4] = {};
    memcpy(page, kEmptyPage, sizeof kEmptyPage);
    int frames = 0;
    stb_vorbis_decode_frame_pushdata(decoder_, page, sizeof page, nullptr, &ready_, &frames);
}

}  // namespace beyond
