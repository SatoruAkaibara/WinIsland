#pragma once
#include <windows.h>
#include <memory>
#include "modules/NotificationQueue.hpp"

namespace island {
class NotificationService {
public:
    NotificationService();
    ~NotificationService();
    void initialize(HWND owner,UINT message);
    void shutdown();
    void enable(bool value);
    void process(double now);
    void checkAccess();
    bool sendTest();
    bool openSource();
    // Writes only package/API/access state. Never reads notification text or requests permission.
    static int writeDiagnostics(const wchar_t* path);
    bool enabled() const;
    bool requesting() const;
    bool packaged() const;
    const std::wstring& status() const;
    NotificationQueue& queue();
private:
    struct Impl;
    std::shared_ptr<Impl> impl_;
    NotificationQueue fallback_;
};
}
