// After composeHdPictures folds coverage into hd_scene's alpha, the coverage
// buffer is available as a full-resolution scratch frame for this effect.
// The two textures live for one viewport and are reset on memory pressure.
bool ONScripter::snapshotHdEffect(SDL_Texture *&frame, SDL_Surface *base, bool overlay, bool upload)
{
    if (!frame) {
        frame = SDL_CreateTexture(renderer, texture_format, SDL_TEXTUREACCESS_STREAMING,
                                  hd_scene->w, hd_scene->h);
        if (!frame) return false;
        SDL_SetTextureScaleMode(frame, SDL_ScaleModeLinear);
    }
    // A pooled destination may have ended its previous crossfade translucent.
    SDL_SetTextureAlphaMod(frame, 255);
    SDL_SetTextureBlendMode(frame, SDL_BLENDMODE_NONE);
    if (SDL_SoftStretchLinear(base, nullptr, hd_coverage, nullptr) != 0) return false;
    const Uint32 alpha = hd_scene->format->Amask;
    for (int y = 0; y < hd_scene->h; ++y) {
        auto *row = reinterpret_cast<Uint32 *>(static_cast<Uint8 *>(hd_coverage->pixels) + y * hd_coverage->pitch);
        const auto *art = reinterpret_cast<const Uint32 *>(static_cast<Uint8 *>(hd_scene->pixels) + y * hd_scene->pitch);
        for (int x = 0; x < hd_scene->w; ++x)
            row[x] = (overlay && (art[x] & alpha) ? art[x] : row[x]) | alpha;
    }
    return !upload || SDL_UpdateTexture(frame, nullptr, hd_coverage->pixels, hd_coverage->pitch) == 0;
}

// Store the tiled NScripter mask in the unused alpha of the opaque destination.
// Scaling the original logical coordinates once avoids a per-frame mask lookup.
bool ONScripter::bakeHdMask(SDL_Surface *mask)
{
    if (!mask || mask->w <= 0 || mask->h <= 0 || mask->format->BytesPerPixel != 4 ||
        SDL_LockSurface(mask) != 0) return false;
    const Uint32 rgb = ~hd_coverage->format->Amask;
    const int shift = hd_coverage->format->Ashift;
    std::vector<int> columns(hd_coverage->w);
    for (int x = 0; x < hd_coverage->w; ++x)
        columns[x] = ((2*x+1)*screen_width / (2*hd_coverage->w)) % mask->w;
    for (int y = 0; y < hd_coverage->h; ++y) {
        const int sy = ((2*y+1)*screen_height / (2*hd_coverage->h)) % mask->h;
        const auto *src = reinterpret_cast<const Uint32 *>(static_cast<Uint8 *>(mask->pixels) + sy * mask->pitch);
        auto *row = reinterpret_cast<Uint32 *>(static_cast<Uint8 *>(hd_coverage->pixels) + y * hd_coverage->pitch);
        for (int x = 0; x < hd_coverage->w; ++x)
            row[x] = (row[x] & rgb) | ((src[columns[x]] & 255u) << shift);
    }
    SDL_UnlockSurface(mask);
    return true;
}

bool ONScripter::uploadHdMask()
{
    void *pixels = nullptr;
    int pitch = 0;
    if (SDL_LockTexture(hd_effect_to, nullptr, &pixels, &pitch) != 0) return false;
    const Uint32 rgb = ~hd_coverage->format->Amask;
    const int shift = hd_coverage->format->Ashift;
    Uint32 alphas[256];
    for (int threshold = 0; threshold < 256; ++threshold) {
        const int delta = hd_effect_fade - threshold;
        Uint32 opacity = hd_effect_kind == 15 ? (delta > 0 ? 255 : 0) : SDL_clamp(delta, 0, 255);
        alphas[threshold] = opacity << shift;
    }
    for (int y = 0; y < hd_coverage->h; ++y) {
        const auto *src = reinterpret_cast<const Uint32 *>(static_cast<Uint8 *>(hd_coverage->pixels) + y * hd_coverage->pitch);
        auto *row = reinterpret_cast<Uint32 *>(static_cast<Uint8 *>(pixels) + y * pitch);
        for (int x = 0; x < hd_coverage->w; ++x)
            row[x] = (src[x] & rgb) | alphas[(src[x] >> shift) & 255u];
    }
    SDL_UnlockTexture(hd_effect_to);
    return true;
}

// The original mosaic samples the bottom left of each block, starting at the
// bottom of the canvas. Round edges only after computing them in game units.
bool ONScripter::uploadHdMosaic()
{
    if (hd_effect_mosaic == hd_effect_last_mosaic && hd_effect_mosaic >= 0) return true;
    void *pixels = nullptr;
    int pitch = 0;
    if (SDL_LockTexture(hd_effect_to, nullptr, &pixels, &pitch) != 0) return false;
    const int block = 160 >> SDL_clamp(hd_effect_mosaic, 0, 5);
    for (int bottom = screen_height; bottom > 0; bottom -= block) {
        const int top = std::max(0, bottom-block);
        const SDL_Rect band = scaleHdRect({0, top, screen_width, bottom-top});
        if (band.h == 0) continue;
        const auto *src = reinterpret_cast<const Uint32 *>(static_cast<Uint8 *>(hd_coverage->pixels)
                                                          + (band.y + band.h - 1) * hd_coverage->pitch);
        auto *row = reinterpret_cast<Uint32 *>(static_cast<Uint8 *>(pixels) + band.y * pitch);
        for (int x = 0; x < screen_width; x += block) {
            const SDL_Rect cell = scaleHdRect({x, top, std::min(block, screen_width-x), bottom-top});
            if (cell.w > 0) std::fill_n(row+cell.x, cell.w, src[cell.x]);
        }
        for (int i = 1; i < band.h; ++i)
            std::memcpy(static_cast<Uint8 *>(pixels) + (band.y+i) * pitch, row, band.w * sizeof(Uint32));
    }
    SDL_UnlockTexture(hd_effect_to);
    hd_effect_last_mosaic = hd_effect_mosaic;
    return true;
}

void ONScripter::prepareHdEffect(int effect_no, SDL_Surface *mask)
{
    clearHdEffect();
    const bool quake = effect_no >= MAX_EFFECT_NUM && effect_no <= MAX_EFFECT_NUM+2;
    const bool masked = effect_no == 15 || effect_no == 18;
    const bool mosaic = effect_no == 16 || effect_no == 17;
    if (!hd_pictures_enabled || (!quake && (effect_no < 2 || effect_no > 18)) || effect_duration <= 1) return;
    const bool next_hd = hasHdArtwork();
    if ((!hd_frame_valid && !next_hd) || !ensureHdViewport()) return;
    if (!quake && !mosaic && !snapshotHdEffect(hd_effect_from, effect_src_surface, hd_frame_valid, true)) return;
    if (effect_no == 16) {
        if (!snapshotHdEffect(hd_effect_to, effect_src_surface, hd_frame_valid, false)) return;
        hd_frame_valid = false;
    } else {
        hd_frame_valid = next_hd && composeHdPictures(refreshMode(), nullptr);
        if (!snapshotHdEffect(hd_effect_to, effect_dst_surface, hd_frame_valid, !masked && !mosaic)) return;
    }
    if (masked && !bakeHdMask(mask)) return;
    if (masked || effect_no == 10) SDL_SetTextureBlendMode(hd_effect_to, SDL_BLENDMODE_BLEND);
    hd_effect_kind = effect_no;
    hd_effect_active = true;
}

void ONScripter::presentHdEffect()
{
    if (hd_effect_kind == 16 || hd_effect_kind == 17) {
        if (uploadHdMosaic()) SDL_RenderCopy(renderer, hd_effect_to, nullptr, &render_view_rect);
        return;
    }
    const bool masked = hd_effect_kind == 15 || hd_effect_kind == 18;
    if (masked && !uploadHdMask()) return;
    if (hd_effect_kind >= MAX_EFFECT_NUM) {
        // The quake displacement is already clipped by the script compositor.
        // Fill only the viewport, preserving letterboxing and renderer state.
        Uint8 r=0, g=0, b=0, a=0;
        SDL_GetRenderDrawColor(renderer, &r, &g, &b, &a);
        SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255);
        SDL_RenderFillRect(renderer, &render_view_rect);
        SDL_SetRenderDrawColor(renderer, r, g, b, a);
    } else {
        SDL_RenderCopy(renderer, hd_effect_from, nullptr, &render_view_rect);
    }
    if (hd_effect_fade >= 0) {
        if (!masked) SDL_SetTextureAlphaMod(hd_effect_to, static_cast<Uint8>(hd_effect_fade));
        SDL_Rect clip;
        if (SDL_IntersectRect(&screen_rect, &dirty_rect.bounding_box, &clip)) {
            const SDL_Rect src = scaleHdRect(clip);
            const SDL_Rect dst = scaledRect(clip, render_view_rect);
            SDL_RenderCopy(renderer, hd_effect_to, &src, &dst);
        }
        return;
    }

    // Reuse the engine's exact shutter, curtain, scroll and quake geometry.
    for (const HdEffectRegion &part : hd_effect_regions) {
        const SDL_Rect src = scaleHdRect(part.src);
        const SDL_Rect dst = scaledRect(part.dst, render_view_rect);
        SDL_RenderCopy(renderer, part.from ? hd_effect_from : hd_effect_to, &src, &dst);
    }
}

void ONScripter::clearHdEffect()
{
    hd_effect_active = false;
    hd_effect_kind = 0;
    hd_effect_regions.clear();
    hd_effect_mosaic = hd_effect_last_mosaic = hd_effect_fade = -1;
}

void ONScripter::releaseHdEffects()
{
    clearHdEffect();
    if (hd_effect_from) SDL_DestroyTexture(hd_effect_from);
    if (hd_effect_to) SDL_DestroyTexture(hd_effect_to);
    hd_effect_from = hd_effect_to = nullptr;
}
