// Included by ONScripter_standing_hd.cpp. All TTF operations run on the
// script/render thread. Never resize or modify the script's cached font faces.
void ONScripter::resetHdText()
{
    hd_page.glyphs.clear();
    hd_page.overflow = false;
    hd_raster_dirty = true;
}

void ONScripter::releaseHdText()
{
    hd_text_layer.deleteSurface();
    hd_raster_dirty = true;
    for (const auto &f : hd_typefaces) TTF_CloseFont(f.face);
    hd_typefaces.clear();
    // Keep logical glyphs: a viewport change or an HD toggle must not advance
    // the script to reconstruct the currently visible page.
}

bool ONScripter::hasHdText() const
{
    return !hd_page.overflow && !hd_page.glyphs.empty();
}

void ONScripter::rememberHdGlyph(FontInfo *font, Uint16 code, SDL_Rect cell, SDL_Rect *clip,
                                SDL_Color color, bool fallback, bool outline, bool rotate)
{
    if (hd_page.overflow || !SDL_HasIntersection(&cell, &screen_rect)) return;
    // Cap metadata even for a script repeatedly overdrawing the same text.
    if (hd_page.glyphs.size() >= 4096) {
        hd_page.overflow = true;
        return;
    }
    const int smaller = SDL_min(font->font_size_xy[0], font->font_size_xy[1]);
    const int points = smaller * screen_ratio1 / screen_ratio2;
    hd_page.glyphs.push_back({cell, clip ? *clip : screen_rect, color, points, code,
                              fallback, outline, rotate});
}

TTF_Font *ONScripter::hdTypeface(int points, int stroke, bool fallback)
{
    for (const auto &f : hd_typefaces)
        if (f.points == points && f.stroke == stroke && f.fallback == fallback)
            return f.face;
    if (!font_file || points < 1 || points > 512) return nullptr;
    std::string path(font_file);
    if (fallback) path = path.substr(0, path.find_last_of('/') + 1) + "fallback.otf";
    TTF_Font *face = TTF_OpenFont(path.c_str(), points);
    if (!face) return nullptr;
    if (stroke) TTF_SetFontOutline(face, stroke);
    if (hd_typefaces.size() >= 8) {
        TTF_CloseFont(hd_typefaces.front().face);
        hd_typefaces.erase(hd_typefaces.begin());
    }
    hd_typefaces.push_back({face, points, stroke, fallback});
    utils::printInfo("HD text %d px, stroke %d, fallback %d\n", points, stroke, int(fallback));
    return face;
}

bool ONScripter::drawHdText()
{
    if (!hasHdText() || !hd_scene || !hd_coverage || hd_scene->h <= screen_height) return false;
    if (!hd_text_layer.image_surface) {
        hd_text_layer.num_of_cells = 1;
        hd_text_layer.allocImage(hd_scene->w, hd_scene->h, texture_format);
        if (!hd_text_layer.image_surface) return false;
        SDL_SetSurfaceBlendMode(hd_text_layer.image_surface, SDL_BLENDMODE_BLEND);
        hd_raster_dirty = true;
    }
    if (hd_raster_dirty) {
        SDL_FillRect(hd_text_layer.image_surface, nullptr, 0);
        hd_raster_count = 0;
        hd_raster_dirty = false;
    }
    const double scale = double(hd_scene->h) / screen_height;
    const SDL_Color white = {255, 255, 255, 255}, black = {0, 0, 0, 255};
    // Rasterize only newly appended glyphs. Cursor changes reuse this bitmap.
    for (; hd_raster_count < hd_page.glyphs.size(); ++hd_raster_count) {
        auto &g = hd_page.glyphs[hd_raster_count];
        const int stroke = g.outline ? int(std::lround(scale)) : 0;
        TTF_Font *face = hdTypeface(int(std::lround(g.points * scale)), stroke, g.fallback);
        if (!face) return false;
        SDL_Surface *glyph = TTF_RenderGlyph_Shaded(face, g.code, white, black);
        if (!glyph) return false;
        // Match the centre of the original glyph box, preserving the original
        // advances and baseline. Intersect with the exact script clip as well.
        const SDL_Rect rect = scaleHdRect(g.cell);
        SDL_Rect clip = scaleHdRect(g.clip);
        const int x = rect.x + (rect.w - (g.rotate ? glyph->h : glyph->w)) / 2;
        const int y = rect.y + (rect.h - (g.rotate ? glyph->w : glyph->h)) / 2;
        hd_text_layer.blendText(glyph, x, y, g.color, &clip, g.rotate);
        SDL_FreeSurface(glyph);
    }
    SDL_Rect dirty;
    SDL_GetClipRect(hd_scene, &dirty);
    SDL_Rect dest = dirty;
    if (SDL_BlitSurface(hd_text_layer.image_surface, &dirty, hd_scene, &dest) != 0) return false;
    // Cover the low-res stroke as well as the new glyph. The extra pixel
    // includes the edge sampled by bilinear scaling of the base texture.
    for (const auto &g : hd_page.glyphs) {
        SDL_Rect padded = {g.cell.x - 1, g.cell.y - 1, g.cell.w + 2, g.cell.h + 2};
        SDL_Rect logical;
        if (SDL_IntersectRect(&padded, &g.clip, &logical)) {
            const SDL_Rect area = scaleHdRect(logical);
            if (SDL_HasIntersection(&area, &dirty))
                SDL_FillRect(hd_coverage, &area, hd_coverage->format->Amask);
        }
    }
    return true;
}
