// The Users files of earlier versions are INI files with two entries. Each holds
// a zero-terminated JSON string, compressed with zlib and written as base64.
// Keep the signature and the directory so those versions can read our files too.
function NovaArchive_Create(filename) {
    if (file_exists(filename)) file_delete(filename);
    ini_open(filename);
    ini_write_string("?", "?", "Xzip by XGASOFT");
    ini_write_string("?", "0", XZIPFILE_ARCADES);
    ini_write_string("?", "1", XZIPFILE_USERS);
    ini_close();
}

// The caller owns the returned buffer. A missing or broken entry has no buffer.
function NovaArchive_Read(filename, entry) {
    ini_open(filename);
    var encoded = ini_read_string(entry, "data", "");
    ini_close();
    if (encoded == "") return -1;

    var packed = buffer_base64_decode(encoded);
    var result = buffer_decompress(packed);
    buffer_delete(packed);
    return result;
}

function NovaArchive_Write(filename, source, entry) {
    if (!file_exists(filename)) return false;
    ini_open(filename);
    if (ini_read_string(entry, "readonly", "false") == "true") {
        ini_close();
        return false;
    }

    var packed = buffer_compress(source, 0, buffer_get_size(source));
    var encoded = buffer_base64_encode(packed, 0, buffer_get_size(packed));
    buffer_delete(packed);
    ini_write_string(entry, "index", entry == XZIPFILE_ARCADES ? "0" : "1");
    ini_write_string(entry, "data", encoded);
    ini_write_string(entry, "path", "");
    ini_write_string(entry, "readonly", "false");
    ini_close();

    // ini_close gives the intended contents even when the write was refused.
    // User_Save may replace the old file only if the copy really has our entry.
    ini_open(filename);
    var saved = ini_read_string(entry, "data", "") == encoded;
    ini_close();
    return saved;
}
