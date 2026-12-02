// ComPtr.h - minimal COM smart pointer (no WRL dependency)
#ifndef CORETEMP_COMPTR_H
#define CORETEMP_COMPTR_H

namespace coretemp {

// Vereiste 34: 34. useful template function or class
// ComPtr<T> is een klassetemplate: dezelfde code beheert een IDXGIFactory1, een IDXGIAdapter1 of
// elke andere COM-interface. De destructor roept Release() aan, zodat COM-objecten op elk pad (ook
// bij een return of fout) vrijgegeven worden.
template <typename T>
class ComPtr {
public:
    ComPtr() = default;
    ComPtr(const ComPtr&) = delete;
    ComPtr& operator=(const ComPtr&) = delete;
    ComPtr(ComPtr&& o) noexcept : p_(o.p_) { o.p_ = nullptr; }
    ComPtr& operator=(ComPtr&& o) noexcept
    {
        if (this != &o) { reset(); p_ = o.p_; o.p_ = nullptr; }
        return *this;
    }
    ~ComPtr() { reset(); }
    void reset() { if (p_) { p_->Release(); p_ = nullptr; } }
    T** put() { reset(); return &p_; }
    T*  get() const { return p_; }
    T*  operator->() const { return p_; }
    explicit operator bool() const { return p_ != nullptr; }
private:
    T* p_ = nullptr;
};

}  // namespace coretemp

#endif  // CORETEMP_COMPTR_H
