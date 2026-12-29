// A driver whose lock also covers the swap. One slow call must not run into another before a picture gets out.
#include "app/shader_turns.h"
#include "tests/system_checks.h"

using namespace beyond;

namespace {

struct Driver {
    ShaderTurns turns;
    SDL_mutex* lock = SDL_CreateMutex();
    SDL_sem* inside = SDL_CreateSemaphore(0);
    SDL_sem* proceed = SDL_CreateSemaphore(0);
    bool parallel = false;
    int submitted = 0, finished = 0, queries = 0, draws = 0, pending = 0;

    ~Driver() {
        SDL_DestroySemaphore(proceed);
        SDL_DestroySemaphore(inside);
        SDL_DestroyMutex(lock);
    }

    void block() {
        SDL_LockMutex(lock);
        SDL_SemPost(inside);
        SDL_SemWait(proceed);
        SDL_UnlockMutex(lock);
    }

    static int run(void* data) {
        auto& d = *static_cast<Driver*>(data);
        d.pending = d.turns.link(3, d.parallel, [&](size_t) { ++d.submitted; }, [&](size_t, bool polls) {
            d.block();
            if (polls && ++d.queries == 1) return false;
            ++d.finished;
            return true;
        });
        d.turns.draw([&] {
            d.block();
            return ++d.draws < 3;
        });
        return 0;
    }
};

void test(bool parallel, bool cancel) {
    Driver d;
    d.parallel = parallel;
    d.turns.shown();  // This picture cannot release even the first wait.
    SDL_Thread* thread = SDL_CreateThread(Driver::run, "driver", &d);
    check(thread != nullptr, "a driver thread");
    if (!thread) return;
    const int operations = parallel ? 7 : 6;
    for (int i = 0; i < operations; ++i) {
        if (SDL_SemWaitTimeout(d.inside, 5000) != 0) {
            check(false, "the driver got another turn");
            break;
        }
        const int attempt = SDL_TryLockMutex(d.lock);
        check(attempt == SDL_MUTEX_TIMEDOUT, "showing is blocked by this driver call");
        if (attempt == 0) SDL_UnlockMutex(d.lock);
        SDL_SemPost(d.proceed);
        const Uint32 start = SDL_GetTicks();
        while (!d.turns.waiting() && SDL_SemValue(d.inside) == 0 && SDL_GetTicks() - start < 5000) SDL_Delay(1);
        check(d.turns.waiting() && !SDL_SemValue(d.inside), "no second driver call before the picture");
        if (!d.turns.waiting()) break;
        check(d.submitted <= i + 1, "at most one new link per picture");
        if (cancel) break;
        const int swap = SDL_TryLockMutex(d.lock);
        check(swap == 0, "the window can show a picture now");
        if (swap == 0) SDL_UnlockMutex(d.lock);
        d.turns.shown();
    }
    d.turns.stop();  // Also releases a worker when the window is closing and cannot show another picture.
    SDL_SemPost(d.proceed);
    SDL_WaitThread(thread, nullptr);
    if (cancel) {
        check(d.submitted == 1 && d.draws == 0, "closing the window cancels the rest");
        return;
    }
    check(d.submitted == 3 && d.finished == 3 && d.draws == 3, "all programs and first drawings ran");
    check(d.queries == (parallel ? 4 : 0) && d.pending == (parallel ? 1 : 0), "poll only when available, retry an unfinished link");
}

}  // namespace

int main() {
    test(false, false);
    test(true, false);
    test(true, true);
    return result();
}
