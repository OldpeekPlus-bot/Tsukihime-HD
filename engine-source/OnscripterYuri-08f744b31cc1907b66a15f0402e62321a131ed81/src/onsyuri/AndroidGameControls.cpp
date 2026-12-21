#if defined(ANDROID)
#include "AndroidGameControls.h"
#include "ONScripter.h"
#include "Utils.h"
#include <SDL_system.h>
#include <jni.h>
#include <algorithm>
#include <cstdint>
#include <string>
#include <sys/stat.h>
#include <utility>
#include <vector>

using namespace AndroidGameControls;

namespace {

void deliver(int request, int state, int notice, const std::vector<std::u16string> *pages)
{
    auto *env = static_cast<JNIEnv *>(SDL_AndroidGetJNIEnv());
    if (!env || env->PushLocalFrame(8) != 0) return;

    auto activity = static_cast<jobject>(SDL_AndroidGetActivity());
    if (activity) {
        jclass activityClass = env->GetObjectClass(activity);
        jmethodID callback = env->GetMethodID(
            activityClass, "onNativePanelUpdate", "(III[Ljava/lang/String;)V");
        jobjectArray text = nullptr;
        if (callback && pages) {
            text = env->NewObjectArray(static_cast<jsize>(pages->size()),
                                       env->FindClass("java/lang/String"), nullptr);
            for (size_t i = 0; text && i < pages->size() && !env->ExceptionCheck(); ++i) {
                const auto &page = (*pages)[i];
                jstring item = env->NewString(reinterpret_cast<const jchar *>(page.data()),
                                              static_cast<jsize>(page.size()));
                if (!item) break;
                env->SetObjectArrayElement(text, static_cast<jsize>(i), item);
                env->DeleteLocalRef(item);
            }
        }
        if (callback && !env->ExceptionCheck()) {
            env->CallVoidMethod(activity, callback, request, state, notice, text);
        }
        if (env->ExceptionCheck()) {
            env->ExceptionClear();
            utils::printError("Unable to return Android game menu state\n");
        }
    }
    env->PopLocalFrame(nullptr);
}

std::u16string displayText(const char *bytes, int count)
{
    std::u16string text;
    bool textButton = false;
    const char *at = bytes;
    const char *end = bytes + count;
    const char *rubySeparator = nullptr;
    const char *rubyEnd = nullptr;
    while (at < end) {
        unsigned char first = static_cast<unsigned char>(*at);
        if (IS_TWO_BYTE(first)) {
            if (coding2utf16->force_utf8) {
                if (end - at < UTF8_N_BYTE(first)) break;
                text.push_back(coding2utf16->convUTF8ToUTF16(&at));
            } else {
                if (end - at < 2) break;
                unsigned index = (static_cast<unsigned>(first) << 8)
                    | static_cast<unsigned char>(at[1]);
                text.push_back(coding2utf16->conv2UTF16(index));
                at += 2;
            }
            continue;
        }
        if (first == '(') {
            rubyEnd = std::find(at + 1, end, ')');
            rubySeparator = std::find(at + 1, rubyEnd, '/');
            if (rubyEnd != end && rubySeparator != rubyEnd) {
                ++at;
                continue;
            }
            rubyEnd = rubySeparator = nullptr;
        }
        if (at == rubySeparator) {
            at = rubyEnd + 1;
            rubyEnd = rubySeparator = nullptr;
            continue;
        }
        if (first == '<' && at + 1 < end && at[1] >= '0' && at[1] <= '9') {
            textButton = true;
            do { ++at; } while (at < end && *at >= '0' && *at <= '9');
            continue;
        }
        if (first == '>' && textButton) {
            textButton = false;
        } else if (first >= 0x20 || first == '\n' || first == '\t') {
            if ((first & 0xe0) == 0xa0 || (first & 0xe0) == 0xc0) {
                text.push_back(first - 0xa0 + 0xff60);
            } else {
                text.push_back(first);
            }
        }
        ++at;
    }
    const auto last = text.find_last_not_of(u" \t\r\n\u3000");
    if (last == std::u16string::npos) return {};
    text.resize(last + 1);
    return text;
}

} // namespace

extern "C" JNIEXPORT jboolean JNICALL
Java_com_yuri_onscripter_ONScripter_nativePanelAction(JNIEnv *, jobject, jint command, jint request)
{
    if (command < OpenOptions || command > DisableHdPictures || !SDL_WasInit(SDL_INIT_EVENTS)) {
        return JNI_FALSE;
    }
    SDL_Event event{};
    event.type = Event;
    event.user.code = command;
    event.user.data1 = reinterpret_cast<void *>(static_cast<intptr_t>(request));
    return SDL_PushEvent(&event) == 1 ? JNI_TRUE : JNI_FALSE;
}

void AndroidGameControls::report(int request, int state, int notice)
{
    deliver(request, state, notice, nullptr);
}

void ONScripter::setAndroidHistoryVisible(bool visible)
{
    if (androidHistoryVisible == visible) return;
    androidHistoryVisible = visible;
    if (accumulation_surface) {
        dirty_rect.fill(screen_width, screen_height);
        flush(refreshMode() | (draw_cursor_flag ? REFRESH_CURSOR_MODE : 0));
    }
}

bool ONScripter::handleAndroidPanelEvent(const SDL_UserEvent &event)
{
    const auto command = static_cast<Command>(event.code);
    if (command == EnableHdPictures || command == DisableHdPictures) {
        setHdPicturesEnabled(command == EnableHdPictures);
        if (accumulation_surface) {
            dirty_rect.fill(screen_width, screen_height);
            flush(refreshMode() | (draw_cursor_flag ? REFRESH_CURSOR_MODE : 0));
        }
        return false;
    }
    const int request = static_cast<int>(reinterpret_cast<intptr_t>(event.data1));
    const bool inStory = current_mode == NORMAL_MODE && system_menu_mode == SYSTEM_NULL
        && (event_mode & WAIT_TEXT_MODE) && (event_mode & (WAIT_INPUT_MODE | WAIT_BUTTON_MODE));
    const bool canPlay = inStory && (event_mode & WAIT_INPUT_MODE);
    const bool canSave = inStory && (save_data_len > 0 || (saveon_flag && internal_saveon_flag));
    struct stat info{};
    const std::string quickPath = std::string(save_dir ? save_dir : "") + "save" + std::to_string(QuickSlot) + ".dat";
    const bool hasQuick = save_dir && (::stat(quickPath.c_str(), &info)==0 ||
        ::stat((quickPath+".bak").c_str(), &info)==0);

    if (command == OpenOptions || command == OpenHistory) {
        androidPanelOpen = true;
        setAndroidHistoryVisible(command == OpenHistory);
        if (command == OpenOptions) {
            const int state = (inStory ? StoryMenu : 0) | (canPlay ? Playback : 0)
                | (automode_flag ? AutoOn : 0) | ((skip_mode & SKIP_NORMAL) ? SkipOn : 0)
                | (hasQuick ? HasQuickSave : 0) | (canSave ? CanQuickSave : 0);
            report(request, state);
        } else {
            std::vector<std::u16string> pages;
            const Page *visible = system_menu_mode == SYSTEM_NULL ? current_page : cached_page;
            if (coding2utf16 && visible) {
                for (const Page *page = start_page; page; page = page->next) {
                    if (page->text && page->text_count > 0) {
                        auto text = displayText(page->text, page->text_count);
                        if (!text.empty()) pages.push_back(std::move(text));
                    }
                    if (page == visible || page->next == start_page) break;
                }
            }
            deliver(request, 0, 0, &pages);
        }
        return false;
    }

    androidPanelOpen = false;
    setAndroidHistoryVisible(false);
    if (command == Close) return false;
    if (command == Auto && automode_flag) {
        automode_flag = false;
        androidPanelBreakPending = false;
        next_time = -1;
        return false;
    }
    if (command == Skip && (skip_mode & SKIP_NORMAL)) {
        skip_mode &= ~SKIP_NORMAL;
        return false;
    }
    if (!inStory || ((command == Auto || command == Skip) && !canPlay)) {
        report(request, 0, 4);
        return false;
    }
    if (command == QuickSave) {
        if (!canSave) {
            report(request, 0, 2);
            return false;
        }
        if (saveon_flag && internal_saveon_flag) storeSaveFile();
        report(request, 0, writeSaveFile(QuickSlot, nullptr, true) == 0 ? 1 : 2);
        return false;
    }
    if (command == QuickLoad && !hasQuick) {
        report(request, 0, 3);
        return false;
    }

    switch (command) {
        case Auto: system_menu_mode = SYSTEM_AUTOMODE; break;
        case Skip: system_menu_mode = SYSTEM_SKIP; break;
        case Save: system_menu_mode = SYSTEM_SAVE; break;
        case Load: system_menu_mode = SYSTEM_LOAD; break;
        case Hide: system_menu_mode = SYSTEM_WINDOWERASE; break;
        case OriginalMenu: system_menu_mode = SYSTEM_MENU; break;
        case QuickLoad: system_menu_mode = SYSTEM_ANDROID_QUICK_LOAD; break;
        default: return false;
    }
    automode_flag = false;
    skip_mode &= ~SKIP_NORMAL;
    current_button_state.button = -1;
    return true;
}
#endif
