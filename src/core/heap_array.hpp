#pragma once

#include <array>
#include <cstddef>
#include <memory>

namespace nvj {

template <class T, size_t N>
class HeapArray {
public:
    using Storage = std::array<T, N>;
    using value_type = T;
    using iterator = typename Storage::iterator;
    using const_iterator = typename Storage::const_iterator;

    HeapArray() = default;
    HeapArray(const HeapArray& other) : data_(other.data_ ? std::make_unique<Storage>(*other.data_) : nullptr) {}
    HeapArray(HeapArray&&) noexcept = default;
    HeapArray& operator=(HeapArray&&) noexcept = default;
    HeapArray& operator=(const HeapArray& other) {
        if (this != &other) {
            assign(other.data_.get());
        }
        return *this;
    }
    HeapArray& operator=(const Storage& items) {
        if (data_.get() != &items) {
            assign(&items);
        }
        return *this;
    }

    static constexpr size_t size() { return N; }
    T& operator[](size_t index) { return items()[index]; }
    const T& operator[](size_t index) const { return view()[index]; }
    T& front() { return items().front(); }
    const T& front() const { return view().front(); }
    T& back() { return items().back(); }
    const T& back() const { return view().back(); }
    typename Storage::iterator begin() { return items().begin(); }
    typename Storage::iterator end() { return items().end(); }
    typename Storage::const_iterator begin() const { return view().begin(); }
    typename Storage::const_iterator end() const { return view().end(); }

    Storage& items() {
        if (!data_) {
            data_ = std::make_unique<Storage>();
        }
        return *data_;
    }
    const Storage& view() const { return data_ ? *data_ : blank(); }
    operator const Storage&() const { return view(); }

    bool operator==(const HeapArray& other) const { return data_ == other.data_ || view() == other.view(); }

private:
    static const Storage& blank() {
        static const auto items = std::make_unique<Storage>();
        return *items;
    }

    void assign(const Storage* items) {
        if (!items) {
            data_.reset();
        } else if (data_) {
            *data_ = *items;
        } else {
            data_ = std::make_unique<Storage>(*items);
        }
    }

    std::unique_ptr<Storage> data_;
};

}
