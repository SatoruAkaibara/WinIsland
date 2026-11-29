#include "FileDropService.hpp"
#include <shellapi.h>
#include <ole2.h>
#include <shlobj.h>
#include <cstring>
#include <new>
#include <atomic>

namespace island {
namespace {
FORMATETC fileFormat() { return {CF_HDROP,nullptr,DVASPECT_CONTENT,-1,TYMED_HGLOBAL}; }
class DropTarget final : public IDropTarget {
public:
    std::function<void(bool)> hover;
    std::function<bool(const std::vector<std::u16string>&)> drop;
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) override {
        if(!out) return E_POINTER;
        *out=nullptr;
        if(IsEqualIID(id,IID_IUnknown) || IsEqualIID(id,IID_IDropTarget)) { *out=static_cast<IDropTarget*>(this); AddRef(); return S_OK; }
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references_; }
    ULONG STDMETHODCALLTYPE Release() override { auto n=--references_; if(!n) delete this; return n; }
    HRESULT STDMETHODCALLTYPE DragEnter(IDataObject* data,DWORD,POINTL,DWORD* effect) override {
        if(!effect) return E_POINTER;
        FORMATETC format=fileFormat(); accepted_=data && SUCCEEDED(data->QueryGetData(&format)) && (*effect&DROPEFFECT_COPY);
        *effect=accepted_?DROPEFFECT_COPY:DROPEFFECT_NONE;
        try { if(accepted_ && hover) hover(true); } catch(...) { accepted_=false; *effect=DROPEFFECT_NONE; return E_FAIL; }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragOver(DWORD,POINTL,DWORD* effect) override {
        if(!effect) return E_POINTER;
        *effect=accepted_ && (*effect&DROPEFFECT_COPY)?DROPEFFECT_COPY:DROPEFFECT_NONE; return S_OK;
    }
    HRESULT STDMETHODCALLTYPE DragLeave() override {
        accepted_=false;
        try { if(hover) hover(false); } catch(...) { return E_FAIL; }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE Drop(IDataObject* data,DWORD,POINTL,DWORD* effect) override {
        if(!effect) return E_POINTER;
        const bool permitted=accepted_ && (*effect&DROPEFFECT_COPY); *effect=DROPEFFECT_NONE;
        bool success=false;
        if(permitted && data) {
            FORMATETC format=fileFormat(); STGMEDIUM medium{};
            if(SUCCEEDED(data->GetData(&format,&medium))) {
                if(medium.tymed==TYMED_HGLOBAL && medium.hGlobal) {
                    const SIZE_T size=GlobalSize(medium.hGlobal);
                    if(size>=24 && size<=FileShelf::maxPayload) {
                        const auto* bytes=static_cast<const std::byte*>(GlobalLock(medium.hGlobal));
                        if(bytes) {
                            try { auto paths=decodeFileDrop({bytes,size}); success=drop && drop(paths); } catch(...) { success=false; }
                            GlobalUnlock(medium.hGlobal);
                        }
                    }
                }
                ReleaseStgMedium(&medium);
            }
        }
        DragLeave();
        if(success) *effect=DROPEFFECT_COPY; // Never advertise a move or tell the source to delete its originals.
        return S_OK;
    }
private:
    std::atomic<ULONG> references_{1};
    bool accepted_=false;
};
class DropSource final : public IDropSource {
public:
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) override {
        if(!out) return E_POINTER;
        *out=nullptr;
        if(IsEqualIID(id,IID_IUnknown) || IsEqualIID(id,IID_IDropSource)) { *out=static_cast<IDropSource*>(this); AddRef(); return S_OK; }
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references_; }
    ULONG STDMETHODCALLTYPE Release() override { auto n=--references_; if(!n) delete this; return n; }
    HRESULT STDMETHODCALLTYPE QueryContinueDrag(BOOL escape,DWORD keys) override {
        if(escape) return DRAGDROP_S_CANCEL;
        return (keys&MK_LBUTTON)?S_OK:DRAGDROP_S_DROP;
    }
    HRESULT STDMETHODCALLTYPE GiveFeedback(DWORD) override { return DRAGDROP_S_USEDEFAULTCURSORS; }
private:
    std::atomic<ULONG> references_{1};
};
class FileDataObject final : public IDataObject {
public:
    explicit FileDataObject(std::vector<std::byte> bytes):bytes_(std::move(bytes)) {}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out) override {
        if(!out) return E_POINTER;
        *out=nullptr;
        if(IsEqualIID(id,IID_IUnknown) || IsEqualIID(id,IID_IDataObject)) { *out=static_cast<IDataObject*>(this); AddRef(); return S_OK; }
        return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef() override { return ++references_; }
    ULONG STDMETHODCALLTYPE Release() override { auto n=--references_; if(!n) delete this; return n; }
    HRESULT STDMETHODCALLTYPE QueryGetData(FORMATETC* f) override {
        if(!f) return E_POINTER;
        if(f->cfFormat!=CF_HDROP) return DV_E_FORMATETC;
        if(f->dwAspect!=DVASPECT_CONTENT) return DV_E_DVASPECT;
        if(f->lindex!=-1) return DV_E_LINDEX;
        return (f->tymed&TYMED_HGLOBAL)?S_OK:DV_E_TYMED;
    }
    HRESULT STDMETHODCALLTYPE GetData(FORMATETC* f,STGMEDIUM* out) override {
        if(!out) return E_POINTER;
        *out={}; const HRESULT result=QueryGetData(f); if(FAILED(result)) return result;
        HGLOBAL memory=GlobalAlloc(GMEM_MOVEABLE,bytes_.size()); if(!memory) return E_OUTOFMEMORY;
        void* destination=GlobalLock(memory); if(!destination) { GlobalFree(memory); return E_OUTOFMEMORY; }
        std::memcpy(destination,bytes_.data(),bytes_.size()); GlobalUnlock(memory);
        out->tymed=TYMED_HGLOBAL; out->hGlobal=memory; out->pUnkForRelease=nullptr; return S_OK;
    }
    HRESULT STDMETHODCALLTYPE GetDataHere(FORMATETC*,STGMEDIUM*) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE GetCanonicalFormatEtc(FORMATETC*,FORMATETC* out) override { if(out) out->ptd=nullptr; return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE SetData(FORMATETC*,STGMEDIUM*,BOOL) override { return E_NOTIMPL; }
    HRESULT STDMETHODCALLTYPE EnumFormatEtc(DWORD direction,IEnumFORMATETC** out) override {
        if(!out) return E_POINTER;
        *out=nullptr;
        if(direction!=DATADIR_GET) return E_NOTIMPL;
        auto f=fileFormat(); return SHCreateStdEnumFmtEtc(1,&f,out);
    }
    HRESULT STDMETHODCALLTYPE DAdvise(FORMATETC*,DWORD,IAdviseSink*,DWORD*) override { return OLE_E_ADVISENOTSUPPORTED; }
    HRESULT STDMETHODCALLTYPE DUnadvise(DWORD) override { return OLE_E_ADVISENOTSUPPORTED; }
    HRESULT STDMETHODCALLTYPE EnumDAdvise(IEnumSTATDATA**) override { return OLE_E_ADVISENOTSUPPORTED; }
private:
    std::atomic<ULONG> references_{1};
    std::vector<std::byte> bytes_;
};
}
FileDropService::~FileDropService() { shutdown(); }
void FileDropService::initialize(HWND owner,std::function<void(bool)> hover,std::function<bool(const std::vector<std::u16string>&)> drop) {
    shutdown(); auto* target=new DropTarget;
    target->hover=std::move(hover); target->drop=std::move(drop);
    const HRESULT result=RegisterDragDrop(owner,target);
    if(FAILED(result)) { target->Release(); throw std::runtime_error("Could not register OLE file drop target"); }
    owner_=owner; target_=target;
}
void FileDropService::shutdown() {
    if(owner_ && IsWindow(owner_)) RevokeDragDrop(owner_);
    if(target_) {
        auto* target=static_cast<DropTarget*>(target_); target->hover={}; target->drop={};
        target_->Release(); target_=nullptr;
    }
    owner_=nullptr;
}
bool FileDropService::dragOut(const std::u16string& path) {
    try {
        const std::wstring file(path.begin(),path.end());
        if(!validPath(path) || GetFileAttributesW(file.c_str())==INVALID_FILE_ATTRIBUTES) return false;
        auto* data=new FileDataObject(encodeFileDrop({path}));
        auto* source=new(std::nothrow) DropSource;
        if(!source) { data->Release(); return false; }
        DWORD effect=DROPEFFECT_NONE;
        const HRESULT result=DoDragDrop(data,source,DROPEFFECT_COPY,&effect);
        source->Release(); data->Release();
        return result==DRAGDROP_S_DROP && effect==DROPEFFECT_COPY;
    } catch(...) { return false; }
}
}
