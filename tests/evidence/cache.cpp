#define SDL_MAIN_HANDLED
#include <SDL.h>
#include <algorithm>
#include <cassert>
#include <vector>
#include <string>
#include <cmath>
#include <cstdio>
namespace utils {
template<class... Args>void printError(Args...){}
template<class... Args>void printInfo(Args...){}
}
constexpr int ArtScale=4;
struct ONScripter {
    struct HdArtSlot {
        Uint32 retryAt = 0;
        std::string name;
        SDL_Surface *surface = nullptr;
        SDL_Rect placement{};
    };
    HdArtSlot hd_standing[3];
    HdArtSlot hd_backdrop;
    std::vector<HdArtSlot> hd_cache;
    bool hd_memory_pressure = false;
    int hd_ram = 0;
    int hd_last_mode = -1;
    void discardHdCache();
    void cacheHdArt(HdArtSlot &slot);
    void trimHdResources();

    int reads=0;
    bool hd_effect_active=false;
    void releaseHdEffects(){}
    void stopHdPreload(){}
    void prepareHdArt(HdArtSlot &slot,const std::string &name,const SDL_Rect *standing);
    SDL_Rect scaleHdRect(SDL_Rect r){return {r.x*2,r.y*2,r.w*2,r.h*2};}
    void backgroundImageRectangles(int,int,SDL_Rect &,SDL_Rect &){assert(false);}
    SDL_Surface *takeHdPreload(const std::string&){return nullptr;}
    SDL_Surface *loadImage(char*,bool *alpha) {
        if(++reads==1)return nullptr;
        *alpha=true;
        return SDL_CreateRGBSurfaceWithFormat(0,512,512,32,SDL_PIXELFORMAT_ARGB8888);
    }
    void test(){
        hd_ram=3000;
        SDL_Rect r{0,0,128,128}; auto &a=hd_standing[0];
        prepareHdArt(a,"A",&r);assert(!a.surface&&a.retryAt);
        prepareHdArt(a,"A",&r);assert(reads==1);
        SDL_Delay(800);prepareHdArt(a,"A",&r);assert(reads==2&&a.surface);
        SDL_Surface *ptr=a.surface;
        prepareHdArt(a,"B",&r);assert(reads==3&&a.surface);
        r.x=80;prepareHdArt(a,"A",&r);assert(reads==3&&ptr==a.surface&&a.placement.x==160);
        for(int i=0;i<14;i++)prepareHdArt(a,std::to_string(i),&r);
        assert(hd_cache.size()==8);
        trimHdResources();assert(hd_cache.empty()&&hd_memory_pressure&&a.surface);
        prepareHdArt(a,"C",&r);assert(hd_cache.empty()&&a.surface);
        SDL_FreeSurface(a.surface);
        puts("PASS: retry delay, same-name recovery, A/B/A decode reuse, position update, LRU bound, low-memory trim");
    }
};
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


int main(){ONScripter g;g.test();}
