// Holds a COM object, as the one of Windows does.
#pragma once
#include <windows.h>
#include <utility>

namespace Microsoft::WRL {
    template <class T> class ComPtr;

    // &pointer, which lets go of what it had: to hand it to a call that fills it
    template <class T> class ComPtrRef {
    public:
        using Held = T;
        explicit ComPtrRef(ComPtr<T>* of) : of_(of) {}
        operator T**() const { return of_->ReleaseAndGetAddressOf(); }
        operator void**() const { return reinterpret_cast<void**>(of_->ReleaseAndGetAddressOf()); }
        operator ComPtr<T>*() const { return of_; }
        template <class B> requires(std::is_base_of_v<B, T> && !std::is_same_v<B, T>) operator B**() const { return reinterpret_cast<B**>(of_->ReleaseAndGetAddressOf()); }
        ComPtr<T>* of() const { return of_; }
    private:
        ComPtr<T>* of_;
    };

    template <class T> class ComPtr {
    public:
        ComPtr() = default;
        ComPtr(std::nullptr_t) {}
        ComPtr(T* p) : p_(p) { if (p_) p_->AddRef(); }
        ComPtr(const ComPtr& o) : ComPtr(o.p_) {}
        ComPtr(ComPtr&& o) noexcept : p_(std::exchange(o.p_, nullptr)) {}
        template <class U> ComPtr(const ComPtr<U>& o) : ComPtr(static_cast<T*>(o.Get())) {}
        ~ComPtr() { Reset(); }
        ComPtr& operator=(ComPtr o) noexcept {
            std::swap(p_, o.p_);
            return *this;
        }

        T* Get() const { return p_; }
        T* operator->() const { return p_; }
        T& operator*() const { return *p_; }
        explicit operator bool() const { return p_ != nullptr; }
        bool operator==(const ComPtr& o) const { return p_ == o.p_; }
        bool operator==(std::nullptr_t) const { return !p_; }

        unsigned long Reset() {
            T* const old = std::exchange(p_, nullptr);
            return old ? static_cast<unsigned long>(old->Release()) : 0;
        }
        T* Detach() { return std::exchange(p_, nullptr); }
        void Attach(T* p) {
            Reset();
            p_ = p;
        }
        void Swap(ComPtr& o) { std::swap(p_, o.p_); }
        HRESULT CopyTo(T** to) const {
            if (p_) p_->AddRef();
            *to = p_;
            return S_OK;
        }
        template <class U> HRESULT As(ComPtr<U>* to) const { return p_->QueryInterface(__uuidof(U), reinterpret_cast<void**>(to->ReleaseAndGetAddressOf())); }

        template <class U> HRESULT As(ComPtrRef<U> to) const { return As(to.of()); }

        T* const* GetAddressOf() const { return &p_; }
        T** GetAddressOf() { return &p_; }
        T** ReleaseAndGetAddressOf() {
            Reset();
            return &p_;
        }

        ComPtrRef<T> operator&() { return ComPtrRef<T>(this); }
    private:
        T* p_ = nullptr;
    };
}

template <class T> constexpr GUID idFor(T**) { return __uuidof(T); }
template <class T> constexpr GUID idFor(const Microsoft::WRL::ComPtrRef<T>&) { return __uuidof(T); }
template <class T> void** placeFor(T** p) { return reinterpret_cast<void**>(p); }
template <class T> void** placeFor(const Microsoft::WRL::ComPtrRef<T>& p) { return p; }
#undef IID_PPV_ARGS
#define IID_PPV_ARGS(p) idFor(p), placeFor(p)
