#pragma once
#include <windows.h>
#include <memory>
#include "modules/MediaState.hpp"

namespace island {
enum class MediaCommand { Toggle, Previous, Next, Seek };
class MediaService {
public:
    MediaService();
    ~MediaService();
    void initialize(HWND owner,UINT message);
    void shutdown();
    void process();
    void nextSource();
    bool command(MediaCommand command,double seekFraction=0);
    const MediaSnapshot& snapshot() const;
private:
    struct Impl;
    std::shared_ptr<Impl> impl_;
};
}
