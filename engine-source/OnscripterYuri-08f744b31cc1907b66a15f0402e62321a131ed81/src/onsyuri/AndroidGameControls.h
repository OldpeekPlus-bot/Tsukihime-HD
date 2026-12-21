#ifndef YUEJI_ANDROID_GAME_CONTROLS_H_
#define YUEJI_ANDROID_GAME_CONTROLS_H_

#include <SDL.h>

namespace AndroidGameControls {
constexpr Uint32 Event = SDL_USEREVENT + 8;
constexpr int QuickSlot = 1000;
enum Command {
    OpenOptions = 1, OpenHistory, Close, Auto, Skip, Save, Load, Hide,
    OriginalMenu, QuickSave, QuickLoad, PreserveLongPress, EnableHdPictures, DisableHdPictures
};
enum Status {
    StoryMenu = 1, Playback = 2, AutoOn = 4, SkipOn = 8,
    HasQuickSave = 16, CanQuickSave = 32
};

void report(int request, int state, int notice = 0);
}

#endif
