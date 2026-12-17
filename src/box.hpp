#pragma once

#include <memory>
#include <utility>

// A heap allocated value with value semantics, used to make recursive variants.
template <typename T> class Box
{
  public:
    Box(T &&value) : contents(new T(std::move(value))) {}
    Box(const T &value) : contents(new T(value)) {}

    Box(const Box &other) : Box(*other.contents) {}
    Box(Box &&other) noexcept = default;
    auto operator=(const Box &other) -> Box &
    {
        if (this != &other)
        {
            contents = std::make_unique<T>(*other.contents);
        }
        return *this;
    }
    auto operator=(Box &&other) noexcept -> Box & = default;

    ~Box() = default;

    auto operator*() -> T & { return *contents; }
    auto operator*() const -> const T & { return *contents; }

    auto operator->() -> T * { return contents.get(); }
    auto operator->() const -> const T * { return contents.get(); }

  private:
    std::unique_ptr<T> contents;
};
