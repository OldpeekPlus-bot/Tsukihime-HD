    // Keep the script's layout (including ruby, justifications and punctuation).
    // Only the final raster resolution changes when HD is on.
    struct HdGlyph {
        SDL_Rect cell;
        SDL_Rect clip;
        SDL_Color color;
        int points;
        Uint16 code;
        bool fallback;
        bool outline;
        bool rotate;
    };
    struct HdTextPage {
        std::vector<HdGlyph> glyphs;
        bool overflow = false;
    };
    struct HdTypeface {
        TTF_Font *face;
        int points;
        int stroke;
        bool fallback;
    };
    HdTextPage hd_page, hd_page_backup;
    std::vector<HdTypeface> hd_typefaces;
    AnimationInfo hd_text_layer;
    size_t hd_raster_count = 0;
    bool hd_raster_dirty = true;
    void resetHdText();
    void releaseHdText();
    bool hasHdText() const;
    bool drawHdText();
    void rememberHdGlyph(FontInfo *font, Uint16 code, SDL_Rect cell, SDL_Rect *clip,
                         SDL_Color color, bool fallback, bool outline, bool rotate);
    TTF_Font *hdTypeface(int points, int stroke, bool fallback);
