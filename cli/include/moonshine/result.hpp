// moonshine/result.hpp
//
// Central Result<T, Error> abstraction (DESIGN.md section 8.1).
#pragma once

#include <utility>

#include "moonshine/error.hpp"

namespace moonshine {

template <typename T, typename E = Error>
class Result {
public:
    Result(T value) : ok_(true), value_(std::move(value)) {}  // NOLINT
    Result(E error) : ok_(false), error_(std::move(error)) {}  // NOLINT

    bool ok() const noexcept { return ok_; }
    explicit operator bool() const noexcept { return ok_; }

    T &value() { return value_; }
    const T &value() const { return value_; }
    T &&take() { return std::move(value_); }

    const E &error() const noexcept { return error_; }

private:
    bool ok_;
    T value_{};
    E error_{};
};

template <typename E>
class Result<void, E> {
public:
    Result() : ok_(true) {}
    Result(E error) : ok_(false), error_(std::move(error)) {}  // NOLINT

    bool ok() const noexcept { return ok_; }
    explicit operator bool() const noexcept { return ok_; }

    const E &error() const noexcept { return error_; }

private:
    bool ok_;
    E error_{};
};

inline Result<void> Ok() { return Result<void>(); }

}  // namespace moonshine
