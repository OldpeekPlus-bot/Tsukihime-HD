#include "ONScripter.h"
#include "Utils.h"

#include <SDL_ttf.h>
#include <SDL_image.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstring>
#include <string>

namespace {
constexpr int ArtScale = 4;
constexpr int MaxFrameWidth = 1920;
constexpr int MaxFrameHeight = 1440;

std::string hdKey(const char *filename, const char *directory)
{
    if (!filename) return {};
    if (*filename == ':') {
        filename = std::strchr(filename, ';');
        if (!filename) return {};
        ++filename;
    }
    std::string name(filename);
    for (char &character : name) {
        character = character == '\\' ? '/' :
            static_cast<char>(std::tolower(static_cast<unsigned char>(character)));
    }
    const size_t extension = name.rfind('.');
    if (name.compare(0, std::strlen(directory), directory) != 0 ||
        extension == std::string::npos || name.substr(extension) != ".jpg") return {};
    return "hd/" + name.substr(0, extension) + ".png";
}

bool blendScaled(SDL_Surface *source, const SDL_Rect &crop, SDL_Surface *destination,
                 SDL_Rect placement, Uint8 alpha)
{
    Uint8 previousAlpha = 255;
    SDL_BlendMode previousBlend = SDL_BLENDMODE_NONE;
    SDL_GetSurfaceAlphaMod(source, &previousAlpha);
    SDL_GetSurfaceBlendMode(source, &previousBlend);
    SDL_SetSurfaceAlphaMod(source, alpha);
    SDL_SetSurfaceBlendMode(source, SDL_BLENDMODE_BLEND);
    const int result = SDL_BlitScaled(source, &crop, destination, &placement);
    SDL_SetSurfaceBlendMode(source, previousBlend);
    SDL_SetSurfaceAlphaMod(source, previousAlpha);
    return result == 0;
}
}

#include "HdText.inc"
#include "HdPreload.inc"

void ONScripter::discardHdCache()
{
    for (auto &entry : hd_cache) SDL_FreeSurface(entry.surface);
    hd_cache.clear();
}

void ONScripter::trimHdResources()
{
    hd_memory_pressure = true;
    stopHdPreload();
    discardHdCache();
    if (!hd_effect_active) releaseHdEffects();
}

void ONScripter::cacheHdArt(HdArtSlot &slot)
{
    if (!slot.surface) return;
    const size_t budget = size_t(hd_memory_pressure ? 0 :
        hd_ram >= 6000 ? 48 : hd_ram >= 3500 ? 28 : hd_ram >= 1800 ? 12 : 4) * 1024 * 1024;
    size_t used = size_t(slot.surface->pitch)*slot.surface->h;
    if (used > budget) { SDL_FreeSurface(slot.surface); slot = {}; return; }
    for (const auto &other : hd_cache) used += size_t(other.surface->pitch)*other.surface->h;
    while (!hd_cache.empty() && (used > budget || hd_cache.size() >= 8)) {
        auto *old = hd_cache.front().surface;
        used -= size_t(old->pitch)*old->h;
        SDL_FreeSurface(old);
        hd_cache.erase(hd_cache.begin());
    }
    hd_cache.push_back(slot);
    slot = {};
}

void ONScripter::setHdPicturesEnabled(bool enabled)
{
    if (hd_pictures_enabled && !enabled) clearHdPictures();
    hd_pictures_enabled = enabled;
    utils::printInfo("HD pictures %s\n", enabled ? "enabled" : "disabled");
}

std::string ONScripter::hdBackdropKey() const
{
    std::string name = hdKey(bg_info.file_name, "image/event/");
    if (!name.empty()) return name;

    // The prologue uses flattened character CGs stored with the scenery.
    name = hdKey(bg_info.file_name, "image/bg/cmo_");
    if (!name.empty() && script_h.cBR->getFileLength(name.c_str())) return name;
    return {};
}

SDL_Rect ONScripter::scaleHdRect(SDL_Rect rect) const
{
    return scaledRect(rect, {0, 0, hd_scene->w, hd_scene->h});
}

SDL_Rect ONScripter::scaledRect(SDL_Rect rect, const SDL_Rect &viewport) const
{
    const double sx = double(viewport.w) / screen_width;
    const double sy = double(viewport.h) / screen_height;
    const int left = int(std::lround(rect.x * sx));
    const int top = int(std::lround(rect.y * sy));
    const int right = int(std::lround((rect.x + rect.w) * sx));
    const int bottom = int(std::lround((rect.y + rect.h) * sy));
    return {viewport.x + left, viewport.y + top, right - left, bottom - top};
}

void ONScripter::prepareHdArt(HdArtSlot &slot, const std::string &name, const SDL_Rect *standing)
{
    const auto pos = standing ? scaleHdRect(*standing) : SDL_Rect{};
    auto fits = [&](const HdArtSlot &item) {
        return item.name == name && item.surface && (!standing ||
            (pos.w == item.surface->w && pos.h == item.surface->h));
    };
    if (fits(slot)) {
        if (standing) slot.placement = pos;
        return;
    }
    if (slot.name == name && slot.retryAt && !SDL_TICKS_PASSED(SDL_GetTicks(), slot.retryAt)) return;
    HdArtSlot old = slot;
    slot = {};
    const auto hit = std::find_if(hd_cache.begin(), hd_cache.end(), fits);
    if (hit != hd_cache.end()) {
        slot = *hit;
        hd_cache.erase(hit);
        if (standing) slot.placement = pos;
    }
    cacheHdArt(old);
    if (slot.surface || name.empty()) return;
    slot.name = name;
    bool hasAlpha = false;
    SDL_Surface *source = takeHdPreload(name);
    if (source) hasAlpha = true;
    else source = loadImage(&slot.name[0], &hasAlpha);
    if (!source) {
        slot.retryAt = SDL_GetTicks() + 750;
        utils::printError("Unable to load HD picture %s\n", name.c_str());
        return;
    }
    const bool validSize = source->w % ArtScale == 0 && source->h % ArtScale == 0 &&
        (!standing || (hasAlpha && source->w == standing->w * ArtScale &&
                       source->h == standing->h * ArtScale));
    if (validSize) {
        SDL_Rect crop = {0, 0, source->w, source->h};
        if (standing) {
            slot.placement = scaleHdRect(*standing);
        } else {
            SDL_Rect logicalCrop, logicalPlacement;
            backgroundImageRectangles(source->w / ArtScale, source->h / ArtScale,
                                      logicalCrop, logicalPlacement);
            crop = {logicalCrop.x * ArtScale, logicalCrop.y * ArtScale,
                    logicalCrop.w * ArtScale, logicalCrop.h * ArtScale};
            slot.placement = scaleHdRect(logicalPlacement);
        }
        // Filter once at the viewport size and retain the smaller surface for later text redraws.
        slot.surface = SDL_CreateRGBSurfaceWithFormat(0, slot.placement.w, slot.placement.h,
                                                       32, source->format->format);
        if (slot.surface && SDL_SoftStretchLinear(source, &crop, slot.surface, nullptr) < 0) {
            SDL_FreeSurface(slot.surface);
            slot.surface = nullptr;
        }
    }
    if (slot.surface) {
        utils::printInfo("HD picture %s (%d x %d)\n", name.c_str(), source->w, source->h);
    } else {
        slot.retryAt = SDL_GetTicks() + 750;
        utils::printError("Unable to scale HD picture %s\n", name.c_str());
    }
    SDL_FreeSurface(source);
}

void ONScripter::drawHdBackdrop(const SDL_Rect &clip)
{
    prepareHdArt(hd_backdrop, hdBackdropKey(), nullptr);
    SDL_Rect placement = scaleHdRect(clip);
    if (!hd_backdrop.surface || !SDL_RectEquals(&placement, &hd_backdrop.placement)) {
        if (SDL_BlitScaled(bg_info.image_surface, &clip, hd_scene, &placement) < 0) {
            hd_scene_failed = true;
            return;
        }
    }
    if (!hd_backdrop.surface) return;
    placement = hd_backdrop.placement;
    SDL_SetSurfaceBlendMode(hd_backdrop.surface, SDL_BLENDMODE_NONE);
    if (SDL_BlitSurface(hd_backdrop.surface, nullptr, hd_scene, &placement) < 0) {
        hd_scene_failed = true;
        return;
    }
    SDL_FillRect(hd_coverage, &placement, hd_coverage->format->Amask);
}

void ONScripter::drawHdLayer(AnimationInfo &anim, int x, int y)
{
    // The original compositor uses the low byte of trans. Its default -1 is opaque.
    const Uint8 alpha = static_cast<Uint8>(anim.trans & 0xff);
    if (hd_scene_failed || !anim.image_surface || alpha == 0 || anim.pos.w <= 0 || anim.pos.h <= 0)
        return;
    if (anim.affine_flag || anim.blending_mode != AnimationInfo::BLEND_NORMAL) {
        hd_scene_failed = true;
        return;
    }

    if (&anim == &text_info && drawHdText()) return;
    const SDL_Rect logical = {x, y, anim.pos.w, anim.pos.h};
    const SDL_Rect placement = scaleHdRect(logical);
    const SDL_Rect original = {anim.current_cell * anim.pos.w, 0, anim.pos.w, anim.pos.h};
    SDL_Surface *source = anim.image_surface;
    SDL_Rect crop = original;

    for (int index = 0; index < 3; ++index) {
        if (&anim != &tachi_info[index]) continue;
        if (anim.num_of_cells != 1 || anim.trans_mode != AnimationInfo::TRANS_ALPHA) break;
        HdArtSlot &slot = hd_standing[index];
        prepareHdArt(slot, hdKey(anim.file_name, "image/tachi/"), &logical);
        if (!slot.surface) break;
        source = slot.surface;
        crop = {0, 0, source->w, source->h};
        // Clear the SD edge as well as drawing the new masked picture.
        if (!blendScaled(anim.image_surface, original, hd_coverage, placement, alpha) ||
            !blendScaled(source, crop, hd_coverage, placement, alpha)) {
            hd_scene_failed = true;
            return;
        }
        break;
    }
    if (!blendScaled(source, crop, hd_scene, placement, alpha)) hd_scene_failed = true;
}

bool ONScripter::hasHdArtwork() const
{
    if (!hd_pictures_enabled || !bg_info.image_surface) return false;
    if (hasHdText() || !hdBackdropKey().empty()) return true;
    if (!all_sprite_hide_flag) {
        for (int order : human_order) {
            if (order < 0) continue;
            const AnimationInfo &sprite = tachi_info[order];
            if (sprite.image_surface && (sprite.trans & 0xff) != 0 &&
                !hdKey(sprite.file_name, "image/tachi/").empty()) {
                return true;
            }
        }
    }
    return false;
}

bool ONScripter::ensureHdViewport()
{
    if (render_view_rect.w <= 0 || render_view_rect.h <= 0) return false;
    if (!hd_ram) hd_ram = SDL_GetSystemRAM();
    const int cap = hd_ram && hd_ram < 1500 ? 1280 : MaxFrameWidth;
    const double scale = std::min({1.0, double(cap) / render_view_rect.w,
                                  double(MaxFrameHeight) / render_view_rect.h});
    const int width = int(render_view_rect.w * scale);
    const int height = int(render_view_rect.h * scale);
    if (!hd_scene || hd_scene->w != width || hd_scene->h != height) {
        clearHdPictures();
        hd_scene = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, texture_format);
        hd_coverage = SDL_CreateRGBSurfaceWithFormat(0, width, height, 32, texture_format);
        hd_texture = SDL_CreateTexture(renderer, texture_format, SDL_TEXTUREACCESS_STREAMING, width, height);
        if (!hd_scene || !hd_coverage || !hd_texture) {
            utils::printError("Unable to create %d x %d HD layer: %s\n", width, height, SDL_GetError());
            clearHdPictures();
            return false;
        }
        SDL_SetTextureBlendMode(hd_texture, SDL_BLENDMODE_BLEND);
        SDL_SetTextureScaleMode(hd_texture, SDL_ScaleModeLinear);
        utils::printInfo("HD viewport %d x %d, game canvas %d x %d\n",
                         width, height, screen_width, screen_height);
    }

    return true;
}

bool ONScripter::composeHdPictures(int refresh_mode, const SDL_Rect *text_rect)
{
    // Only the glyph (including its shadow) has changed on a direct text draw.
    // Keep the rest of the last complete HD frame in the streaming texture.
    SDL_Rect clip = screen_rect;
    if (text_rect && hd_frame_valid) {
        const SDL_Rect padded = {text_rect->x-1, text_rect->y-1, text_rect->w+2, text_rect->h+2};
        if (!SDL_IntersectRect(&padded, &screen_rect, &clip)) return hd_frame_valid;
    }
    SDL_Rect pixels = scaleHdRect(clip);
    if (pixels.w <= 0 || pixels.h <= 0) return hd_frame_valid;
    SDL_SetClipRect(hd_scene, &pixels);
    SDL_SetClipRect(hd_coverage, &pixels);
    SDL_FillRect(hd_coverage, &pixels, 0);
    hd_scene_failed = false;
    refreshSurface(hd_scene, &clip, refresh_mode);
    SDL_SetClipRect(hd_scene, nullptr);
    SDL_SetClipRect(hd_coverage, nullptr);
    if (hd_scene_failed) return false;

    // Leave the original composited pixels in place outside the replacement artwork.
    const Uint32 mask = hd_scene->format->Amask;
    for (int y = pixels.y; y < pixels.y + pixels.h; ++y) {
        auto *draw = reinterpret_cast<Uint32 *>(static_cast<Uint8 *>(hd_scene->pixels) + y * hd_scene->pitch);
        const auto *coverage = reinterpret_cast<const Uint32 *>(
            static_cast<const Uint8 *>(hd_coverage->pixels) + y * hd_coverage->pitch);
        for (int x = pixels.x; x < pixels.x + pixels.w; ++x)
            draw[x] = (draw[x] & ~mask) | ((coverage[x] & mask) ? mask : 0);
    }
    auto *start = static_cast<Uint8 *>(hd_scene->pixels)
        + pixels.y * hd_scene->pitch + pixels.x * sizeof(Uint32);
    return SDL_UpdateTexture(hd_texture, &pixels, start, hd_scene->pitch) == 0;
}

void ONScripter::presentHdPictures(int refresh_mode, const SDL_Rect &rect)
{
    if (refresh_mode == REFRESH_EFFECT_FRAME) {
        if (hd_effect_active) presentHdEffect();
        return;
    }
    if (refresh_mode == REFRESH_NONE_MODE || !hasHdArtwork() || !ensureHdViewport()) {
        hd_frame_valid = false;
        return;
    }
    const bool direct_text = refresh_mode == REFRESH_DIRECT_TEXT;
    if (direct_text || refresh_mode == REFRESH_EFFECT_END) refresh_mode = refreshMode();
    const int mode = refresh_mode & ~REFRESH_CURSOR_MODE;
    const bool cursor = (refresh_mode & REFRESH_CURSOR_MODE) && mode == hd_last_mode &&
        rect.w <= 96 && rect.h <= 96;
    const bool retry = hd_backdrop.retryAt || hd_standing[0].retryAt ||
        hd_standing[1].retryAt || hd_standing[2].retryAt;
    hd_frame_valid = composeHdPictures(refresh_mode, !retry && (direct_text || cursor) ? &rect : nullptr);
    hd_last_mode = mode;
    if (hd_frame_valid) SDL_RenderCopy(renderer, hd_texture, nullptr, &render_view_rect);
}

#include "HdEffects.inc"

void ONScripter::clearHdPictures()
{
    releaseHdEffects();
    releaseHdText();
    stopHdPreload();
    discardHdCache();
    hd_last_mode = -1;
    hd_frame_valid = false;
    if (hd_texture) SDL_DestroyTexture(hd_texture);
    SDL_FreeSurface(hd_scene);
    SDL_FreeSurface(hd_coverage);
    hd_texture = nullptr;
    hd_scene = nullptr;
    hd_coverage = nullptr;
    for (HdArtSlot &sprite : hd_standing) {
        SDL_FreeSurface(sprite.surface);
        sprite = HdArtSlot{};
    }
    SDL_FreeSurface(hd_backdrop.surface);
    hd_backdrop = HdArtSlot{};
}
