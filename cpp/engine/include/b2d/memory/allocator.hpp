#pragma once

#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <memory>
#include <new>
#include <type_traits>
#include <utility>

namespace b2d {

template <typename T>
struct DefaultDeleter {
  constexpr DefaultDeleter() noexcept = default;

  void operator()(T* pointer) const noexcept {
    if constexpr (std::is_array_v<T>) {
      delete[] pointer;
    } else {
      delete pointer;
    }
  }
};

template <typename T>
using UniquePtr = std::unique_ptr<T, DefaultDeleter<T>>;

template <typename T, typename... Args>
[[nodiscard]] UniquePtr<T> makeUnique(Args&&... args) {
  return UniquePtr<T>(new T(std::forward<Args>(args)...));
}

template <typename T>
[[nodiscard]] UniquePtr<T[]> makeUniqueArray(std::size_t count) {
  return UniquePtr<T[]>(new T[count]());
}

class Arena {
 public:
  explicit Arena(std::size_t capacity) noexcept
      : block_(static_cast<std::byte*>(::operator new(capacity, std::nothrow))), capacity_(capacity) {}

  Arena(const Arena&) = delete;
  Arena& operator=(const Arena&) = delete;

  Arena(Arena&& other) noexcept
      : block_(other.block_), capacity_(other.capacity_), offset_(other.offset_), highWater_(other.highWater_) {
    other.block_ = nullptr;
    other.capacity_ = 0;
    other.offset_ = 0;
    other.highWater_ = 0;
  }

  Arena& operator=(Arena&& other) noexcept {
    if (this == &other) return *this;
    ::operator delete(block_);
    block_ = other.block_;
    capacity_ = other.capacity_;
    offset_ = other.offset_;
    highWater_ = other.highWater_;
    other.block_ = nullptr;
    other.capacity_ = 0;
    other.offset_ = 0;
    other.highWater_ = 0;
    return *this;
  }

  ~Arena() { ::operator delete(block_); }

  [[nodiscard]] void* allocate(std::size_t size, std::size_t alignment) noexcept {
    if (block_ == nullptr || size == 0) return nullptr;
    const std::size_t mask = alignment - 1u;
    const std::size_t aligned = (offset_ + mask) & ~mask;
    if (aligned + size > capacity_) return nullptr;
    offset_ = aligned + size;
    if (offset_ > highWater_) highWater_ = offset_;
    return block_ + aligned;
  }

  template <typename T, typename... Args>
  [[nodiscard]] T* create(Args&&... args) {
    void* memory = allocate(sizeof(T), alignof(T));
    if (memory == nullptr) return nullptr;
    return new (memory) T(std::forward<Args>(args)...);
  }

  void reset() noexcept { offset_ = 0; }

  [[nodiscard]] std::size_t capacity() const noexcept { return capacity_; }
  [[nodiscard]] std::size_t used() const noexcept { return offset_; }
  [[nodiscard]] std::size_t highWater() const noexcept { return highWater_; }
  [[nodiscard]] bool valid() const noexcept { return block_ != nullptr; }

 private:
  std::byte* block_ = nullptr;
  std::size_t capacity_ = 0;
  std::size_t offset_ = 0;
  std::size_t highWater_ = 0;
};

class Pool {
 public:
  Pool(std::size_t blockSize, std::size_t blockCount)
      : blockSize_(blockSize < sizeof(void*) ? sizeof(void*) : blockSize), blockCount_(blockCount) {
    storage_.reset(new (std::nothrow) std::byte[blockSize_ * blockCount_]);
    freeList_.reset(new (std::nothrow) void*[blockCount_]);
    if (storage_ == nullptr || freeList_ == nullptr) {
      blockCount_ = 0;
      return;
    }
    for (std::size_t index = 0; index < blockCount_; ++index) {
      freeList_[index] = storage_.get() + blockSize_ * index;
    }
    freeCount_ = blockCount_;
  }

  [[nodiscard]] void* acquire() noexcept {
    if (freeCount_ == 0) return nullptr;
    void* block = freeList_[--freeCount_];
    ++used_;
    return block;
  }

  void release(void* block) noexcept {
    if (block == nullptr || freeCount_ >= blockCount_) return;
    freeList_[freeCount_++] = block;
    --used_;
  }

  [[nodiscard]] std::size_t capacity() const noexcept { return blockCount_; }
  [[nodiscard]] std::size_t used() const noexcept { return used_; }
  [[nodiscard]] std::size_t available() const noexcept { return freeCount_; }
  [[nodiscard]] std::size_t blockSize() const noexcept { return blockSize_; }

 private:
  std::size_t blockSize_;
  std::size_t blockCount_;
  std::size_t freeCount_ = 0;
  std::size_t used_ = 0;
  std::unique_ptr<std::byte[]> storage_;
  std::unique_ptr<void*[]> freeList_;
};

[[nodiscard]] inline std::size_t hashCombine(std::size_t seed, std::size_t value) noexcept {
  seed ^= value + 0x9e3779b97f4a7c15ull + (seed << 6u) + (seed >> 2u);
  return seed;
}

struct PairHash {
  template <typename A, typename B>
  [[nodiscard]] std::size_t operator()(const std::pair<A, B>& pair) const noexcept {
    return hashCombine(std::hash<A>{}(pair.first), std::hash<B>{}(pair.second));
  }
};

}
