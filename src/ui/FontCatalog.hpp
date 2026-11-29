#pragma once
#include <windows.h>
#include <dwrite.h>
#include <wrl/client.h>
#include <atomic>
#include <array>
#include <string>
#include <vector>
#include <utility>

namespace island::ui {
template<class T> using FontPtr=Microsoft::WRL::ComPtr<T>;
struct ResolvedFonts {
    std::wstring display=L"Segoe UI",text=L"Segoe UI",mono=L"Segoe UI";
    FontPtr<IDWriteFontCollection> displayCollection,textCollection,monoCollection;
};
inline bool fontFamilyExists(IDWriteFontCollection* collection,const wchar_t* family) {
    UINT32 index=0; BOOL exists=FALSE;
    return collection && SUCCEEDED(collection->FindFamilyName(family,&index,&exists)) && exists;
}
namespace font_detail {
// GDI FR_PRIVATE registration does not expose app-local fonts to DirectWrite.
class Enumerator final : public IDWriteFontFileEnumerator {
public:
    Enumerator(IDWriteFactory* factory,std::vector<std::wstring> files):factory_(factory),files_(std::move(files)) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** result) override {
        if(!result) return E_POINTER;
        *result=nullptr;
        if(id==__uuidof(IUnknown) || id==__uuidof(IDWriteFontFileEnumerator)) {
            *result=static_cast<IDWriteFontFileEnumerator*>(this); AddRef(); return S_OK;
        }
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
    ULONG STDMETHODCALLTYPE Release() override { const auto n=--refs_; if(!n) delete this; return n; }
    HRESULT STDMETHODCALLTYPE MoveNext(BOOL* next) override {
        if(!next) return E_POINTER;
        *next=FALSE; current_.Reset();
        while(index_<files_.size()) {
            const auto& path=files_[index_++];
            if(FAILED(factory_->CreateFontFileReference(path.c_str(),nullptr,&current_))) continue;
            BOOL supported=FALSE; DWRITE_FONT_FILE_TYPE fileType{}; DWRITE_FONT_FACE_TYPE faceType{}; UINT32 faces=0;
            if(SUCCEEDED(current_->Analyze(&supported,&fileType,&faceType,&faces)) && supported && faces) { *next=TRUE; break; }
            current_.Reset();
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetCurrentFontFile(IDWriteFontFile** file) override {
        if(!file) return E_POINTER;
        *file=current_.Get();
        if(!*file) return E_FAIL;
        (*file)->AddRef(); return S_OK;
    }
private:
    std::atomic<ULONG> refs_{1};
    FontPtr<IDWriteFactory> factory_;
    std::vector<std::wstring> files_;
    std::size_t index_=0;
    FontPtr<IDWriteFontFile> current_;
};
class Loader final : public IDWriteFontCollectionLoader {
public:
    explicit Loader(std::vector<std::wstring> files):files_(std::move(files)) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** result) override {
        if(!result) return E_POINTER;
        *result=nullptr;
        if(id==__uuidof(IUnknown) || id==__uuidof(IDWriteFontCollectionLoader)) {
            *result=static_cast<IDWriteFontCollectionLoader*>(this); AddRef(); return S_OK;
        }
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++refs_; }
    ULONG STDMETHODCALLTYPE Release() override { const auto n=--refs_; if(!n) delete this; return n; }
    HRESULT STDMETHODCALLTYPE CreateEnumeratorFromKey(IDWriteFactory* factory,void const*,UINT32,IDWriteFontFileEnumerator** result) override {
        if(!factory || !result) return E_POINTER;
        *result=nullptr;
        try { *result=new Enumerator(factory,files_); return S_OK; } catch(...) { return E_OUTOFMEMORY; }
    }
private:
    std::atomic<ULONG> refs_{1};
    std::vector<std::wstring> files_;
};
inline std::vector<std::wstring> localFiles() {
    std::array<wchar_t,32768> executable{};
    const auto size=GetModuleFileNameW(nullptr,executable.data(),static_cast<DWORD>(executable.size()));
    if(!size || size>=executable.size()) return {};
    std::wstring folder(executable.data(),size);
    folder.resize(folder.find_last_of(L"\\/")+1);
    std::vector<std::wstring> files;
    unsigned long long total=0;
    for(const auto& directory:{folder+L"assets\\fonts\\",folder+L"fonts\\"}) {
        for(const auto* pattern:{L"*.otf",L"*.ttf"}) {
            WIN32_FIND_DATAW entry{}; HANDLE find=FindFirstFileW((directory+pattern).c_str(),&entry);
            if(find==INVALID_HANDLE_VALUE) continue;
            do {
                if(files.size()>=16) break;
                if((entry.dwFileAttributes&(FILE_ATTRIBUTE_DIRECTORY|FILE_ATTRIBUTE_REPARSE_POINT)) || entry.nFileSizeHigh || !entry.nFileSizeLow
                    || entry.nFileSizeLow>16*1024*1024 || total+entry.nFileSizeLow>64*1024*1024) continue;
                files.push_back(directory+entry.cFileName); total+=entry.nFileSizeLow;
            } while(FindNextFileW(find,&entry));
            FindClose(find);
        }
    }
    return files;
}
class Catalog {
public:
    explicit Catalog(IDWriteFactory* factory):factory_(factory) {
        if(!factory_) return;
        factory_->GetSystemFontCollection(&system_,FALSE);
        auto files=localFiles();
        if(!files.empty()) {
            loader_.Attach(new Loader(std::move(files)));
            if(SUCCEEDED(factory_->RegisterFontCollectionLoader(loader_.Get()))) {
                registered_=true;
                constexpr unsigned key=1;
                factory_->CreateCustomFontCollection(loader_.Get(),&key,sizeof(key),&local_);
            }
        }
        auto choose=[&](std::wstring& name,FontPtr<IDWriteFontCollection>& collection,
            std::initializer_list<const wchar_t*> apple,std::initializer_list<const wchar_t*> windows) {
            for(auto* candidate:apple) if(fontFamilyExists(local_.Get(),candidate)) { name=candidate; collection=local_; return; }
            for(auto* candidate:apple) if(fontFamilyExists(system_.Get(),candidate)) { name=candidate; collection=system_; return; }
            for(auto* candidate:windows) if(fontFamilyExists(system_.Get(),candidate)) { name=candidate; collection=system_; return; }
        };
        choose(fonts_.display,fonts_.displayCollection,{L"SF Pro Display",L"SF Pro",L"SF Pro Rounded"},
            {L"Segoe UI Variable Display",L"Segoe UI Variable",L"Segoe UI"});
        choose(fonts_.text,fonts_.textCollection,{L"SF Pro Text",L"SF Pro",L"SF Pro Rounded"},
            {L"Segoe UI Variable Text",L"Segoe UI Variable",L"Segoe UI"});
        fonts_.mono=fonts_.text; fonts_.monoCollection=fonts_.textCollection;
        for(auto* collection:{local_.Get(),system_.Get()}) if(fontFamilyExists(collection,L"SF Mono")) {
            fonts_.mono=L"SF Mono"; fonts_.monoCollection=collection; break;
        }
    }
    ~Catalog() {
        fonts_={}; local_.Reset(); system_.Reset();
        if(registered_) factory_->UnregisterFontCollectionLoader(loader_.Get());
    }
    const ResolvedFonts& fonts() const { return fonts_; }
private:
    FontPtr<IDWriteFactory> factory_;
    FontPtr<Loader> loader_;
    FontPtr<IDWriteFontCollection> local_,system_;
    ResolvedFonts fonts_;
    bool registered_=false;
};
}
inline ResolvedFonts resolveAppleFonts(IDWriteFactory* factory) {
    if(!factory) return {};
    // One catalog/collection lifetime shared by the island and Settings.
    static font_detail::Catalog catalog(factory);
    return catalog.fonts();
}
inline void applyTabularFigures(IDWriteFactory* factory,IDWriteTextLayout* layout,UINT32 length) {
    if(!factory || !layout || !length) return;
    FontPtr<IDWriteTypography> typography;
    if(SUCCEEDED(factory->CreateTypography(&typography)) && SUCCEEDED(typography->AddFontFeature({DWRITE_FONT_FEATURE_TAG_TABULAR_FIGURES,1})))
        layout->SetTypography(typography.Get(),{0,length});
}
}
