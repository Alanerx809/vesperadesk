#include "OutboundDragDrop.hpp"
#include <windows.h>
#include <ole2.h>
#include <shlobj.h>
#include <atomic>
#include <cstring>
#include <string>

namespace VesperaDesk {

namespace {

class FileDropSource final : public IDropSource {
public:
    ULONG STDMETHODCALLTYPE AddRef() override {
        return ++refCount_;
    }

    ULONG STDMETHODCALLTYPE Release() override {
        ULONG count = --refCount_;
        if (count == 0) {
            delete this;
        }
        return count;
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override {
        if (ppvObject == nullptr) {
            return E_POINTER;
        }
        if (riid == IID_IUnknown || riid == IID_IDropSource) {
            *ppvObject = static_cast<IDropSource*>(this);
            AddRef();
            return S_OK;
        }
        *ppvObject = nullptr;
        return E_NOINTERFACE;
    }

    HRESULT STDMETHODCALLTYPE QueryContinueDrag(BOOL fEscapePressed, DWORD grfKeyState) override {
        if (fEscapePressed) {
            return DRAGDROP_S_CANCEL;
        }
        if ((grfKeyState & MK_LBUTTON) == 0) {
            return DRAGDROP_S_DROP;
        }
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GiveFeedback(DWORD) override {
        return DRAGDROP_S_USEDEFAULTCURSORS;
    }

private:
    std::atomic<ULONG> refCount_{ 1 };
};

class SingleFileDataObject final : public IDataObject {
public:
    explicit SingleFileDataObject(const std::wstring& absolutePath)
        : filePath_(absolutePath) {}

    ULONG STDMETHODCALLTYPE AddRef() override {
        return ++refCount_;
    }

    ULONG STDMETHODCALLTYPE Release() override {
        ULONG count = --refCount_;
        if (count == 0) {
            delete this;
        }
        return count;
    }

    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override {
        if (ppvObject == nullptr) {
            return E_POINTER;
        }
        if (riid == IID_IUnknown || riid == IID_IDataObject) {
            *ppvObject = static_cast<IDataObject*>(this);
            AddRef();
            return S_OK;
        }
        *ppvObject = nullptr;
        return E_NOINTERFACE;
    }

    HRESULT STDMETHODCALLTYPE GetData(FORMATETC* pformatetcIn, STGMEDIUM* pmedium) override {
        if (pformatetcIn == nullptr || pmedium == nullptr) {
            return E_POINTER;
        }
        if (pformatetcIn->cfFormat != CF_HDROP || (pformatetcIn->tymed & TYMED_HGLOBAL) == 0) {
            return DV_E_FORMATETC;
        }

        SIZE_T pathBytes = (filePath_.size() + 2) * sizeof(wchar_t);
        SIZE_T totalBytes = sizeof(DROPFILES) + pathBytes;
        HGLOBAL memoryHandle = GlobalAlloc(GHND | GMEM_SHARE, totalBytes);
        if (memoryHandle == nullptr) {
            return E_OUTOFMEMORY;
        }

        DROPFILES* dropFiles = static_cast<DROPFILES*>(GlobalLock(memoryHandle));
        if (dropFiles == nullptr) {
            GlobalFree(memoryHandle);
            return E_OUTOFMEMORY;
        }

        dropFiles->pFiles = sizeof(DROPFILES);
        dropFiles->fWide = TRUE;
        wchar_t* destination = reinterpret_cast<wchar_t*>(reinterpret_cast<BYTE*>(dropFiles) + sizeof(DROPFILES));
        std::memcpy(destination, filePath_.c_str(), (filePath_.size() + 1) * sizeof(wchar_t));
        destination[filePath_.size() + 1] = L'\0';
        GlobalUnlock(memoryHandle);

        pmedium->tymed = TYMED_HGLOBAL;
        pmedium->hGlobal = memoryHandle;
        pmedium->pUnkForRelease = nullptr;
        return S_OK;
    }

    HRESULT STDMETHODCALLTYPE GetDataHere(FORMATETC*, STGMEDIUM*) override {
        return E_NOTIMPL;
    }

    HRESULT STDMETHODCALLTYPE QueryGetData(FORMATETC* pformatetc) override {
        if (pformatetc == nullptr) {
            return E_POINTER;
        }
        if (pformatetc->cfFormat == CF_HDROP && (pformatetc->tymed & TYMED_HGLOBAL) != 0) {
            return S_OK;
        }
        return DV_E_FORMATETC;
    }

    HRESULT STDMETHODCALLTYPE GetCanonicalFormatEtc(FORMATETC*, FORMATETC* pformatetcOut) override {
        if (pformatetcOut != nullptr) {
            pformatetcOut->ptd = nullptr;
        }
        return E_NOTIMPL;
    }

    HRESULT STDMETHODCALLTYPE SetData(FORMATETC*, STGMEDIUM*, BOOL) override {
        return E_NOTIMPL;
    }

    HRESULT STDMETHODCALLTYPE EnumFormatEtc(DWORD dwDirection, IEnumFORMATETC** ppenumFormatEtc) override {
        if (dwDirection == DATADIR_GET) {
            FORMATETC format{};
            format.cfFormat = CF_HDROP;
            format.dwAspect = DVASPECT_CONTENT;
            format.lindex = -1;
            format.tymed = TYMED_HGLOBAL;
            return SHCreateStdEnumFmtEtc(1, &format, ppenumFormatEtc);
        }
        return E_NOTIMPL;
    }

    HRESULT STDMETHODCALLTYPE DAdvise(FORMATETC*, DWORD, IAdviseSink*, DWORD*) override {
        return OLE_E_ADVISENOTSUPPORTED;
    }

    HRESULT STDMETHODCALLTYPE DUnadvise(DWORD) override {
        return OLE_E_ADVISENOTSUPPORTED;
    }

    HRESULT STDMETHODCALLTYPE EnumDAdvise(IEnumSTATDATA**) override {
        return OLE_E_ADVISENOTSUPPORTED;
    }

private:
    std::atomic<ULONG> refCount_{ 1 };
    std::wstring filePath_;
};

}

bool OutboundDragDrop::beginFileDragOut(const std::filesystem::path& filePath) {
    if (!std::filesystem::exists(filePath)) {
        return false;
    }

    std::error_code errorCode;
    std::filesystem::path absolutePath = std::filesystem::canonical(filePath, errorCode);
    if (errorCode) {
        absolutePath = std::filesystem::absolute(filePath, errorCode);
    }

    IDataObject* dataObject = new SingleFileDataObject(absolutePath.wstring());
    IDropSource* dropSource = new FileDropSource();

    DWORD performedEffect = DROPEFFECT_NONE;
    HRESULT dragResult = DoDragDrop(dataObject, dropSource, DROPEFFECT_COPY | DROPEFFECT_MOVE, &performedEffect);

    dropSource->Release();
    dataObject->Release();

    return (dragResult == DRAGDROP_S_DROP && performedEffect != DROPEFFECT_NONE);
}

}
