#include <windows.h>
#include <objbase.h>
#include <ole2.h>
#include <roapi.h>
#include <cwchar>
#include <shellapi.h>
#include "platform/IslandWindow.hpp"

int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    int argc=0;
    auto argv=CommandLineToArgvW(GetCommandLineW(),&argc);
    if(!argv) return 2;
    if(argc>1 && std::wcscmp(argv[1],L"--diagnose-notifications")==0) {
        int result=2;
        if(argc==3) {
            const HRESULT runtime=RoInitialize(RO_INIT_SINGLETHREADED);
            if(SUCCEEDED(runtime)) {
                result=island::NotificationService::writeDiagnostics(argv[2]);
                RoUninitialize();
            }
        }
        LocalFree(argv); return result;
    }
    const std::wstring qaFolder=argc==3 && std::wcscmp(argv[1],L"--verify-ui")==0?argv[2]:L"";
    const bool inspect=!qaFolder.empty() || (argc==2 && std::wcscmp(argv[1],L"--inspect")==0);
    LocalFree(argv);
    HANDLE mutex = CreateMutexW(nullptr,FALSE,inspect?L"Local\\WinIsland.Native.inspect":L"Local\\WinIsland.Native.0.1");
    if (!mutex) return 1;
    if (GetLastError() == ERROR_ALREADY_EXISTS) { CloseHandle(mutex); return 0; }
    const HRESULT initialized = OleInitialize(nullptr);
    if (FAILED(initialized)) { CloseHandle(mutex); return 1; }
    const HRESULT runtime=RoInitialize(RO_INIT_SINGLETHREADED);
    if(FAILED(runtime)) { OleUninitialize(); CloseHandle(mutex); return 1; }
    int result = 1;
    try { island::IslandWindow app(instance,inspect); result = qaFolder.empty()?app.run():app.verifyUI(qaFolder.c_str()); }
    catch (const island::GraphicsError& error) {
        wchar_t message[256]{};
        swprintf_s(message,L"WinIsland could not initialize or recover its graphics device (0x%08X). Check your graphics driver and Windows 11 installation.",static_cast<unsigned>(error.code));
        MessageBoxW(nullptr,message,L"WinIsland",MB_OK|MB_ICONERROR);
    }
    catch (...) { MessageBoxW(nullptr,L"WinIsland could not start. Check that the app can access your desktop and tray.",L"WinIsland",MB_OK|MB_ICONERROR); }
    RoUninitialize(); OleUninitialize(); CloseHandle(mutex); return result;
}
