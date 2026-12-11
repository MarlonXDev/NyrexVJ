#pragma once

#include <cstddef>
#include <vector>

namespace nvj {

template <class T, size_t N>
class SparseArray {
public:
    class const_iterator {
    public:
        const_iterator(const SparseArray* owner, size_t index) : owner_(owner), index_(index) {}
        const T& operator*() const { return (*owner_)[index_]; }
        const T* operator->() const { return &(*owner_)[index_]; }
        const_iterator& operator++() {
            ++index_;
            return *this;
        }
        bool operator==(const const_iterator& other) const { return index_ == other.index_; }
        bool operator!=(const const_iterator& other) const { return index_ != other.index_; }

    private:
        const SparseArray* owner_;
        size_t index_;
    };

    static constexpr size_t size() { return N; }
    T& operator[](size_t index) {
        if (index >= items_.size()) {
            items_.resize(index + 1);
        }
        return items_[index];
    }
    const T& operator[](size_t index) const {
        static const T none{};
        return index < items_.size() ? items_[index] : none;
    }
    const_iterator begin() const { return const_iterator(this, 0); }
    const_iterator end() const { return const_iterator(this, N); }
    void clear() { items_.clear(); }
    void trim() {
        static const T none{};
        while (!items_.empty() && items_.back() == none) {
            items_.pop_back();
        }
    }
    size_t stored() const { return items_.size(); }
    bool operator==(const SparseArray& other) const {
        const size_t count = items_.size() > other.items_.size() ? items_.size() : other.items_.size();
        for (size_t i = 0; i < count; ++i) {
            if (!((*this)[i] == other[i])) {
                return false;
            }
        }
        return true;
    }

private:
    std::vector<T> items_;
};

}
