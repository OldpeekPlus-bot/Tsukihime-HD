// arc1.nsa contains uncompressed PNGs. The worker owns its stream and never
// touches the script reader, the rendering context, the LRU or the file log.
namespace {
Uint32 preloadBE32(const Uint8 *p)
{
    return (Uint32(p[0]) << 24) | (Uint32(p[1]) << 16) | (Uint32(p[2]) << 8) | p[3];
}

SDL_Surface *readHdPng(SDL_RWops *arc, const std::string &key)
{
    Uint8 header[6];
    if (SDL_RWread(arc, header, 1, sizeof(header)) != sizeof(header)) return nullptr;
    const unsigned count = (unsigned(header[0]) << 8) | header[1];
    const Uint32 base = preloadBE32(header + 2);
    const Sint64 size = SDL_RWsize(arc);
    if (base <= 6 || base > 1024*1024 || base > size) return nullptr;
    std::vector<Uint8> table(base-6);
    if (SDL_RWread(arc, table.data(), 1, table.size()) != table.size()) return nullptr;
    size_t pos = 0;
    for (unsigned n = 0; n < count; ++n) {
        const size_t begin = pos;
        while (pos < table.size() && table[pos]) ++pos;
        if (table.size()-pos < 14) return nullptr;
        const size_t len = pos-begin;
        const Uint8 *entry = &table[pos+1];
        pos += 14; // name terminator, compression, offset, size, original size
        if (len != key.size()) continue;
        size_t i = 0;
        for (; i < len; ++i) {
            const int c = table[begin+i];
            if ((c == '\\' ? '/' : SDL_tolower(c)) != key[i]) break;
        }
        if (i != len) continue;
        const Sint64 offset = Sint64(base) + preloadBE32(entry+1);
        const Uint32 length = preloadBE32(entry+5);
        if (entry[0] != 0 || length != preloadBE32(entry+9) ||
            length < 33 || length > 16*1024*1024 || offset+length > size ||
            SDL_RWseek(arc, offset, RW_SEEK_SET) != offset) return nullptr;

        Uint8 *bytes = static_cast<Uint8 *>(SDL_malloc(length));
        if (!bytes) return nullptr;
        SDL_Surface *image = nullptr;
        if (SDL_RWread(arc, bytes, 1, length) == length &&
            !SDL_memcmp(bytes, "\x89PNG\r\n\x1a\n", 8) &&
            Uint64(preloadBE32(bytes+16))*preloadBE32(bytes+20) <= 8*1024*1024) {
            if (SDL_RWops *src = SDL_RWFromConstMem(bytes, int(length))) {
                image = IMG_LoadPNG_RW(src);
                SDL_RWclose(src);
            }
        }
        SDL_free(bytes);
        return image;
    }
    return nullptr;
}
}

int SDLCALL ONScripter::runHdPreload(void *opaque)
{
    auto &job = *static_cast<HdPreloadJob *>(opaque);
    SDL_SetThreadPriority(SDL_THREAD_PRIORITY_LOW);
    if (SDL_RWops *arc = SDL_RWFromFile(job.path.c_str(), "rb")) {
        SDL_Surface *raw = readHdPng(arc, job.key);
        SDL_RWclose(arc);
        if (raw && (raw->format->format != job.format || raw->pitch != raw->w*4)) {
            job.decoded = SDL_ConvertSurfaceFormat(raw, job.format, 0);
            SDL_FreeSurface(raw);
        } else {
            job.decoded = raw;
        }
    }
    SDL_AtomicSet(&job.done, 1);
    return 0;
}

void ONScripter::scheduleHdPreload()
{
    if (!hd_pictures_enabled || !archive_path || !image_surface) return;
    const char *next = script_h.getNext();
    if (!next || !*next || next == hd_preload_cursor) return;
    auto &job = hd_preload;
    if (job.worker && !SDL_AtomicGet(&job.done)) return;

    // Guess only from literal paths. Decisions, branches and variable names
    // remain entirely under NScripter control. Misses use the normal loader.
    hd_preload_cursor = next;
    size_t length = 0;
    while (length < 8192 && next[length]) ++length;
    std::string script(next, length);
    for (char &ch : script)
        ch = ch == '\\' ? '/' : char(SDL_tolower(static_cast<Uint8>(ch)));
    size_t pos = 0;
    while ((pos = script.find("image/", pos)) != std::string::npos) {
        const size_t begin = pos;
        pos += 6;
        if (script.compare(pos, 6, "tachi/") && script.compare(pos, 6, "event/") &&
            script.compare(pos, 7, "bg/cmo_")) continue;
        const size_t end = script.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789_/-", pos);
        if (end == std::string::npos || script.compare(end, 4, ".jpg")) continue;
        const std::string key = "hd/" + script.substr(begin, end-begin) + ".png";
        if (hd_backdrop.name == key) continue;
        bool cached = false;
        for (const auto &slot : hd_standing) cached |= slot.name == key;
        for (const auto &slot : hd_cache) cached |= slot.name == key;
        if (cached) continue;
        if (job.worker && job.key == key) return;
        if (job.worker) stopHdPreload();
        hd_preload_cursor = next;
        job.key = key;
        job.path = std::string(archive_path) + "arc1.nsa";
        job.format = texture_format;
        SDL_AtomicSet(&job.done, 0);
        job.worker = SDL_CreateThread(runHdPreload, "HD-PNG", &job);
        return;
    }
    if (job.worker) {
        stopHdPreload();
        hd_preload_cursor = next;
    }
}

SDL_Surface *ONScripter::takeHdPreload(const std::string &name)
{
    auto &job = hd_preload;
    if (!job.worker || job.key != name) return nullptr;
    // Finish the exact requested decode once. Never submit an SD placeholder.
    SDL_WaitThread(job.worker, nullptr);
    job.worker = nullptr;
    SDL_Surface *image = job.decoded;
    job.decoded = nullptr;
    job.key.clear();
    hd_preload_cursor = nullptr;
    if (image) {
        if (filelog_flag)
            script_h.findAndAddLog(script_h.log_info[ScriptHandler::FILE_LOG], name.c_str(), true);
        utils::printInfo("HD preload hit %s\n", name.c_str());
    }
    return image;
}

void ONScripter::stopHdPreload()
{
    auto &job = hd_preload;
    if (job.worker) SDL_WaitThread(job.worker, nullptr);
    job.worker = nullptr;
    SDL_FreeSurface(job.decoded);
    job.decoded = nullptr;
    job.key.clear();
    hd_preload_cursor = nullptr;
}

