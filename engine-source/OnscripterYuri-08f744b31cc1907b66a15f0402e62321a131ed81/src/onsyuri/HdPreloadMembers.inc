    // Single-flight read-ahead. Only the game thread starts and joins a job.
    struct HdPreloadJob {
        std::string path, key;
        Uint32 format = 0;
        SDL_Thread *worker = nullptr;
        SDL_atomic_t done{};
        SDL_Surface *decoded = nullptr;
    } hd_preload;
    const char *hd_preload_cursor = nullptr;
    static int SDLCALL runHdPreload(void *opaque);
    void scheduleHdPreload();
    SDL_Surface *takeHdPreload(const std::string &name);
    void stopHdPreload();

