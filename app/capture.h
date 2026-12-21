#pragma once
#include <windows.h>
#include <malloc.h>
#include <string>
#include "model.h"

inline std::string utf8(const std::wstring &s) {
    int n = WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, NULL, 0, NULL, NULL);
    std::vector<char> buf(n + 1);
    WideCharToMultiByte(CP_UTF8, 0, s.c_str(), -1, &buf[0], n, NULL, NULL);
    return &buf[0];
}
inline std::wstring wide(const std::string &s) {
    int n = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, NULL, 0);
    std::vector<wchar_t> buf(n + 1);
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &buf[0], n);
    return &buf[0];
}

// Use only the playback headers. VLC's umbrella header pulls in stdbool.h,
// which is unavailable in the Visual Studio 2010 C++ runtime.
#include <vlc/libvlc.h>
#include <vlc/libvlc_renderer_discoverer.h>
#include <vlc/libvlc_media.h>
#include <vlc/libvlc_media_player.h>

enum InputSource { UsbCamera, VideoFile, NetworkCamera, TestVideo };
inline bool isVideoFile(int type) { return type == VideoFile || type == TestVideo; }

class Capture {
    libvlc_instance_t *instance;
    libvlc_media_player_t *player;
    unsigned char *buffer;
    CRITICAL_SECTION mutex;
    bool counting;
    Matcher detector;
    static void *__cdecl lock(void *self, void **planes) {
        *planes = ((Capture *)self)->buffer;
        return NULL;
    }
    static void __cdecl display(void *self, void *) {
        Capture &cam = *(Capture *)self;
        std::vector<Box> detected;
        if (!cam.types.empty()) {
            cam.detector.prepare(cam.buffer);
            cam.detector.detect(cam.types, cam.confidence, detected);
        }
        cam.enter();
        cam.boxes.swap(detected);
        memcpy(&cam.image[0], cam.buffer, Counter::N * 4);
        if (cam.counting)
            cam.session.count(cam.boxes, cam.counter);
        ++cam.frames;
        cam.leave();
    }

  public:
    std::vector<Category> types;
    Session session;
    int confidence;
    std::vector<Box> boxes;
    Counter counter;
    std::vector<unsigned char> image;
    unsigned frames;
    Capture() : instance(0), player(0), counting(false), confidence(82), image(Counter::N * 4), frames(0) {
        InitializeCriticalSection(&mutex);
        buffer = (unsigned char *)_aligned_malloc(Counter::N * 4, 32);
    }
    ~Capture() {
        close();
        if (instance)
            libvlc_release(instance);
        _aligned_free(buffer);
        DeleteCriticalSection(&mutex);
    }
    bool init() {
        if (!buffer)
            return false;
        const char *args[] = {"--no-audio", "--no-video-title-show", "--quiet", "--avcodec-hw=none"};
        instance = libvlc_new(4, args);
        return instance != NULL;
    }
    void enter() { EnterCriticalSection(&mutex); }
    void leave() { LeaveCriticalSection(&mutex); }
    void start() {
        enter();
        counter.reset();
        session.reset(types.size(), counter);
        counting = true;
        leave();
    }
    int status() { return player ? libvlc_media_player_get_state(player) : -1; }
    void close() {
        enter();
        counting = false;
        leave();
        if (player) {
            libvlc_media_player_stop(player);
            libvlc_media_player_release(player);
            player = 0;
        }
    }
    bool open(int type, const std::wstring &input, bool run) {
        close();
        frames = 0;
        boxes.clear();
        counting = run;
        counter.reset();
        session.reset(types.size(), counter);
        std::string src = utf8(input);
        libvlc_media_t *media =
            isVideoFile(type)
                ? libvlc_media_new_path(instance, src.c_str())
                : libvlc_media_new_location(instance, type == UsbCamera ? "dshow://" : src.c_str());
        if (!media)
            return false;
        if (type == UsbCamera)
            libvlc_media_add_option(media, (":dshow-vdev=" + src).c_str());
        if (type == NetworkCamera)
            libvlc_media_add_option(media, ":rtsp-tcp");
        player = libvlc_media_player_new_from_media(media);
        libvlc_media_release(media);
        if (!player)
            return false;
        libvlc_video_set_format(player, "RV32", Counter::W, Counter::H, Counter::W * 4);
        libvlc_video_set_callbacks(player, lock, NULL, display, this);
        if (libvlc_media_player_play(player) == 0)
            return true;
        close();
        return false;
    }
};
