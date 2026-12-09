#pragma once

#include "b2d/math/scalar.hpp"

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <cstdint>
#include <initializer_list>
#include <memory>
#include <new>
#include <string>
#include <type_traits>
#include <utility>

namespace b2d {

template <typename T>
class Vector {
 public:
  using value_type = T;
  using iterator = T*;
  using const_iterator = const T*;
  using size_type = std::size_t;

  Vector() noexcept = default;

  explicit Vector(size_type count) { resize(count); }

  Vector(size_type count, const T& value) { resize(count, value); }

  Vector(std::initializer_list<T> values) { append(values.begin(), values.size()); }

  Vector(const Vector& other) { append(other.data_, other.size_); }

  Vector(Vector&& other) noexcept : data_(other.data_), size_(other.size_), capacity_(other.capacity_) {
    other.data_ = nullptr;
    other.size_ = 0;
    other.capacity_ = 0;
  }

  Vector& operator=(const Vector& other) {
    if (this == &other) return *this;
    clear();
    append(other.data_, other.size_);
    return *this;
  }

  Vector& operator=(Vector&& other) noexcept {
    if (this == &other) return *this;
    destroyAll();
    ::operator delete(data_);
    data_ = other.data_;
    size_ = other.size_;
    capacity_ = other.capacity_;
    other.data_ = nullptr;
    other.size_ = 0;
    other.capacity_ = 0;
    return *this;
  }

  Vector& operator=(std::initializer_list<T> values) {
    clear();
    append(values.begin(), values.size());
    return *this;
  }

  ~Vector() { destroyAll(); }

  void reserve(size_type capacity) {
    if (capacity <= capacity_) return;
    T* memory = static_cast<T*>(::operator new(capacity * sizeof(T), std::align_val_t{alignof(T)}, std::nothrow));
    if (memory == nullptr) throw std::bad_alloc();
    for (size_type index = 0; index < size_; ++index) {
      new (memory + index) T(std::move(data_[index]));
      data_[index].~T();
    }
    ::operator delete(data_, std::align_val_t{alignof(T)});
    data_ = memory;
    capacity_ = capacity;
  }

  void resize(size_type count) {
    if (count < size_) {
      for (size_type index = count; index < size_; ++index) data_[index].~T();
      size_ = count;
      return;
    }
    if (count > capacity_) reserve(growCapacity(count));
    for (size_type index = size_; index < count; ++index) new (data_ + index) T();
    size_ = count;
  }

  void resize(size_type count, const T& value) {
    if (count < size_) {
      for (size_type index = count; index < size_; ++index) data_[index].~T();
      size_ = count;
      return;
    }
    if (count > capacity_) reserve(growCapacity(count));
    for (size_type index = size_; index < count; ++index) new (data_ + index) T(value);
    size_ = count;
  }

  void clear() noexcept {
    for (size_type index = 0; index < size_; ++index) data_[index].~T();
    size_ = 0;
  }

  void shrink_to_fit() {
    if (size_ == capacity_) return;
    if (size_ == 0) {
      ::operator delete(data_, std::align_val_t{alignof(T)});
      data_ = nullptr;
      capacity_ = 0;
      return;
    }
    T* memory = static_cast<T*>(::operator new(size_ * sizeof(T), std::align_val_t{alignof(T)}, std::nothrow));
    if (memory == nullptr) return;
    for (size_type index = 0; index < size_; ++index) {
      new (memory + index) T(std::move(data_[index]));
      data_[index].~T();
    }
    ::operator delete(data_, std::align_val_t{alignof(T)});
    data_ = memory;
    capacity_ = size_;
  }

  template <typename... Args>
  T& emplace_back(Args&&... args) {
    if (size_ == capacity_) reserve(growCapacity(size_ + 1));
    new (data_ + size_) T(std::forward<Args>(args)...);
    return data_[size_++];
  }

  void push_back(const T& value) { emplace_back(value); }
  void push_back(T&& value) { emplace_back(std::move(value)); }

  template <typename It>
  void append(It first, size_type count) {
    if (count == 0) return;
    if (size_ + count > capacity_) reserve(growCapacity(size_ + count));
    for (size_type index = 0; index < count; ++index) new (data_ + size_ + index) T(*(first + index));
    size_ += count;
  }

  template <typename It>
  void append(It first, It last) {
    for (; first != last; ++first) emplace_back(*first);
  }

  template <typename It>
  void insert(size_type position, It first, It last) {
    const size_type count = static_cast<size_type>(std::distance(first, last));
    if (count == 0) return;
    if (position >= size_) {
      append(first, count);
      return;
    }
    if (size_ + count > capacity_) reserve(growCapacity(size_ + count));
    for (size_type index = size_; index > position; --index) {
      new (data_ + index + count - 1) T(std::move(data_[index - 1]));
      data_[index - 1].~T();
    }
    size_type offset = 0;
    for (auto it = first; it != last; ++it, ++offset) new (data_ + position + offset) T(*it);
    size_ += count;
  }

  void insert(size_type position, const T& value) { insert(position, &value, &value + 1); }

  void eraseAt(size_type position) {
    if (position >= size_) return;
    data_[position].~T();
    for (size_type index = position; index + 1 < size_; ++index) {
      new (data_ + index) T(std::move(data_[index + 1]));
      data_[index + 1].~T();
    }
    --size_;
  }

  void eraseRange(size_type position, size_type count) {
    if (position >= size_ || count == 0) return;
    const size_type end = position + count > size_ ? size_ : position + count;
    for (size_type index = position; index < end; ++index) data_[index].~T();
    const size_type removed = end - position;
    for (size_type index = position; index + removed < size_; ++index) {
      new (data_ + index) T(std::move(data_[index + removed]));
      data_[index + removed].~T();
    }
    size_ -= removed;
  }

  void swapRemove(size_type position) {
    if (position >= size_) return;
    if (position != size_ - 1) {
      data_[position].~T();
      new (data_ + position) T(std::move(data_[size_ - 1]));
    }
    data_[size_ - 1].~T();
    --size_;
  }

  void pop_back() {
    if (size_ == 0) return;
    data_[size_ - 1].~T();
    --size_;
  }

  [[nodiscard]] T& operator[](size_type index) noexcept { return data_[index]; }
  [[nodiscard]] const T& operator[](size_type index) const noexcept { return data_[index]; }

  [[nodiscard]] T& at(size_type index) {
    if (index >= size_) throw std::out_of_range("Vector::at");
    return data_[index];
  }

  [[nodiscard]] const T& at(size_type index) const {
    if (index >= size_) throw std::out_of_range("Vector::at");
    return data_[index];
  }

  [[nodiscard]] T& front() noexcept { return data_[0]; }
  [[nodiscard]] const T& front() const noexcept { return data_[0]; }
  [[nodiscard]] T& back() noexcept { return data_[size_ - 1]; }
  [[nodiscard]] const T& back() const noexcept { return data_[size_ - 1]; }

  [[nodiscard]] T* data() noexcept { return data_; }
  [[nodiscard]] const T* data() const noexcept { return data_; }
  [[nodiscard]] size_type size() const noexcept { return size_; }
  [[nodiscard]] size_type capacity() const noexcept { return capacity_; }
  [[nodiscard]] bool empty() const noexcept { return size_ == 0; }
  [[nodiscard]] bool contains(const T& value) const noexcept { return std::find(begin(), end(), value) != end(); }

  [[nodiscard]] iterator begin() noexcept { return data_; }
  [[nodiscard]] iterator end() noexcept { return data_ + size_; }
  [[nodiscard]] const_iterator begin() const noexcept { return data_; }
  [[nodiscard]] const_iterator end() const noexcept { return data_ + size_; }
  [[nodiscard]] const_iterator cbegin() const noexcept { return data_; }
  [[nodiscard]] const_iterator cend() const noexcept { return data_ + size_; }

  [[nodiscard]] size_type findIndex(const T& value) const noexcept {
    for (size_type index = 0; index < size_; ++index) {
      if (data_[index] == value) return index;
    }
    return npos;
  }

  [[nodiscard]] bool removeValue(const T& value) noexcept {
    const size_type index = findIndex(value);
    if (index == npos) return false;
    swapRemove(index);
    return true;
  }

  static constexpr size_type npos = static_cast<size_type>(-1);

 private:
  [[nodiscard]] static size_type growCapacity(size_type required) noexcept {
    size_type next = capacity_ == 0 ? size_type{4} : capacity_ * 2;
    if (next < required) next = required;
    return next;
  }

  void destroyAll() noexcept {
    for (size_type index = 0; index < size_; ++index) data_[index].~T();
    ::operator delete(data_, std::align_val_t{alignof(T)});
    data_ = nullptr;
    size_ = 0;
    capacity_ = 0;
  }

  T* data_ = nullptr;
  size_type size_ = 0;
  size_type capacity_ = 0;
};

template <typename T>
[[nodiscard]] inline bool operator==(const Vector<T>& left, const Vector<T>& right) noexcept {
  if (left.size() != right.size()) return false;
  for (std::size_t index = 0; index < left.size(); ++index) {
    if (!(left[index] == right[index])) return false;
  }
  return true;
}

}
