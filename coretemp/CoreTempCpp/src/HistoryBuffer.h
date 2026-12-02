// HistoryBuffer.h - fixed size ring buffer with manual memory management
#ifndef CORETEMP_HISTORYBUFFER_H
#define CORETEMP_HISTORYBUFFER_H

#include <algorithm>
#include <cstddef>

namespace coretemp {

// Vereiste 34: 34. useful template function or class
// Klassetemplate: een ringbuffer van de laatste N waarden van eender welk type T. ThermalGuard
// gebruikt hem om de laatste temperaturen te middelen, zodat één korte piek geen alarm veroorzaakt.
template <typename T>
class HistoryBuffer {
public:
    // Vereiste 41: 41. dynamic memory allocation (new)
    // De array met metingen wordt met new[] aangemaakt omdat de grootte pas tijdens het uitvoeren
    // bekend is (parameter van de constructor). De klasse is eigenaar van het geheugen, niemand
    // anders moet het vrijgeven.
    explicit HistoryBuffer(std::size_t capacity = 8)
        : capacity_(capacity > 0 ? capacity : 1), data_(new T[capacity_]()), head_(0), count_(0)
    {
    }

    // Vereiste 23: 23. at least 2 copy constructors
    // Diepe kopie: een door de compiler gegenereerde kopie zou enkel de pointer kopiëren en beide
    // buffers zouden in hun destructor dezelfde array met delete[] vrijgeven (double free). Daarom
    // alloceert de kopieerconstructor een eigen array.
    HistoryBuffer(const HistoryBuffer& other)
        : capacity_(other.capacity_), data_(new T[other.capacity_]), head_(other.head_), count_(other.count_)
    {
        std::copy(other.data_, other.data_ + capacity_, data_);
    }

    HistoryBuffer& operator=(const HistoryBuffer& other)
    {
        if (this != &other) {           // protects against "buffer = buffer"
            HistoryBuffer copy(other);  // copy-and-swap: strong exception safety
            std::swap(capacity_, copy.capacity_);
            std::swap(data_, copy.data_);
            std::swap(head_, copy.head_);
            std::swap(count_, copy.count_);
        }
        return *this;
    }

    // Vereiste 42: 42. dynamic memory removing (delete or kill children)
    // De array die in de constructor met new[] is aangemaakt, wordt hier met delete[] vrijgegeven.
    // Vereiste 24: 24. at least 2 destructors
    // Destructor van HistoryBuffer: zonder deze destructor zou het geheugen van de ringbuffer nooit
    // worden vrijgegeven (memory leak).
    ~HistoryBuffer() { delete[] data_; }

    void push(const T& value)
    {
        data_[head_] = value;
        head_ = (head_ + 1) % capacity_;
        if (count_ < capacity_) ++count_;
    }
    void clear() { head_ = 0; count_ = 0; }

    std::size_t size() const { return count_; }
    std::size_t capacity() const { return capacity_; }

    T average() const
    {
        if (count_ == 0) return T();
        T sum = T();
        for (std::size_t i = 0; i < count_; ++i) sum += data_[i];
        return sum / static_cast<T>(count_);
    }

private:
    std::size_t capacity_;
    T*          data_;
    std::size_t head_;
    std::size_t count_;
};

}  // namespace coretemp

#endif  // CORETEMP_HISTORYBUFFER_H
