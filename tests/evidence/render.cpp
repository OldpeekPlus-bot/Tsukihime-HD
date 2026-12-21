#include <SDL.h>
#include <SDL_image.h>
#include <algorithm>
#include <cstring>
#include <vector>
#include <string>
#include <cassert>
#include <cmath>
#include <cstdio>
#define MAX_EFFECT_NUM 256
struct ONScripter {
#include "HdEffectsMembers.inc"
   int screen_width=64,screen_height=48,effect_duration=500;
   SDL_Rect screen_rect{0,0,64,48}, render_view_rect{0,0,160,120};
   struct { SDL_Rect bounding_box; } dirty_rect{screen_rect};
   Uint32 texture_format=SDL_PIXELFORMAT_ARGB8888;
   SDL_Surface *hd_scene,*hd_coverage,*effect_src_surface,*effect_dst_surface;
   SDL_Renderer *renderer;
   bool hd_pictures_enabled=true,hd_frame_valid=true;
   bool hasHdArtwork(){return true;}
   bool ensureHdViewport(){return true;}
   int refreshMode(){return 1;}
   bool composeHdPictures(int, void *){SDL_FillRect(hd_scene,nullptr,0xff00ff00);return true;}
   SDL_Rect scaledRect(SDL_Rect r,const SDL_Rect &v) const;
   SDL_Rect scaleHdRect(SDL_Rect r) const;
   void test(){
     auto make=[&](int w,int h){return SDL_CreateRGBSurfaceWithFormat(0,w,h,32,texture_format);};
     SDL_Surface *screen=make(160,120);
     renderer=SDL_CreateSoftwareRenderer(screen);assert(renderer);
     hd_scene=make(160,120);hd_coverage=make(160,120);
     effect_src_surface=make(64,48);effect_dst_surface=make(64,48);
     SDL_Surface *mask=make(64,48);
     SDL_FillRect(mask,nullptr,0xff000000);
     SDL_Rect right{32,0,32,48};SDL_FillRect(mask,&right,0xffffffff);
     auto pixel=[&](int x,int y){return ((Uint32*)screen->pixels)[y*160+x]&0xffffff;};
     SDL_Texture *pool=nullptr;
     for(int n:{10,15,18,16,17,256,257,258}){
       hd_frame_valid=true;
       SDL_FillRect(hd_scene,nullptr,0xffff0000);
       prepareHdEffect(n,mask);assert(hd_effect_active);
       if(pool)assert(hd_effect_to==pool);
       pool=hd_effect_to;
       if(n==10)hd_effect_fade=128;
       if(n==15)hd_effect_fade=120;
       if(n==18)hd_effect_fade=256;
       if(n==16||n==17)hd_effect_mosaic=3;
       if(n>=256)hd_effect_regions.push_back({{0,0,60,44},{4,4,60,44},false});
       presentHdEffect();SDL_RenderPresent(renderer);
       printf("Mode %d: %06x %06x %06x\n",n,pixel(1,1),pixel(30,60),pixel(120,60));fflush(stdout);
       if(n==15||n==18){assert(pixel(30,60)==0xff00);assert((n==15 && pixel(120,60)==0xff0000) || (n==18 && (pixel(120,60)>>16)>=253 && (pixel(120,60)&65535)<=256));}
       if(n==16||n==17)assert(pixel(30,60)==(n==16?0xff0000:0xff00));
       if(n>=256)assert(pixel(1,1)==0 && pixel(30,60)==0xff00);
       clearHdEffect();
     }
     releaseHdEffects();assert(!hd_effect_from&&!hd_effect_to);
   }
};
#include "HdEffects.inc"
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

int main(int argc,char **argv){
   ONScripter game; game.test();
   assert(argc==2);
   printf("RAM %d MiB\n",SDL_GetSystemRAM());
   for(auto k:{"hd/image/tachi/cel_t01a.png","hd/image/event/stk_e03.png","hd/image/bg/cmo_01.png"}){
      SDL_RWops *file=SDL_RWFromFile(argv[1],"rb");assert(file);
      SDL_Surface *s=readHdPng(file,k);assert(s);
      printf("Decoded %s %d x %d\n",k,s->w,s->h);
      SDL_FreeSurface(s);SDL_RWclose(file);
   }
   printf("PASS\n");
}
