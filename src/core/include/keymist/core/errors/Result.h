#pragma once

#include "keymist/core/errors/Error.h"

#include <optional>
#include <stdexcept>
#include <type_traits>
#include <utility>
#include <variant>

namespace keymist::core::errors
{

// Thrown only for programming errors: reading value() from a failed Result or
// error() from a successful one. Ordinary operational failures are represented
// by the Result itself and never throw.
class BadResultAccess : public std::logic_error
{
public:
    BadResultAccess() : std::logic_error("Result accessed in the wrong state")
    {
    }
};

// A lightweight value-or-error container for operations that may fail.
//
// `Result<T>` holds either a T (success) or an E (failure, Error by default).
// `Result<void>` holds either success or an E. Values may be move-only.
//
// Usage:
//
//   Result<Project> loadProject(const Path &path);
//
//   auto result = loadProject(path);
//   if (!result)
//   {
//       return result.error();
//   }
//   Project project = std::move(result).value();
//
// Do not use Result for conditions that are not failures (for example, a
// boolean answer). Do not use exceptions for expected failures that Result can
// represent.
template <typename T, typename E = Error> class [[nodiscard]] Result
{
    static_assert(!std::is_void_v<T>,
                  "Use Result<void, E> for operations without a value");
    static_assert(!std::is_reference_v<T>, "Result cannot hold a reference");
    static_assert(!std::is_same_v<std::remove_cv_t<T>, std::remove_cv_t<E>>,
                  "Result value and error types must differ");

public:
    using value_type = T;
    using error_type = E;

    Result(T value) : storage_(std::in_place_index<0>, std::move(value))
    {
    }

    Result(E error) : storage_(std::in_place_index<1>, std::move(error))
    {
    }

    Result(const Result &) = default;
    Result(Result &&) = default;
    Result &operator=(const Result &) = default;
    Result &operator=(Result &&) = default;
    ~Result() = default;

    [[nodiscard]] static Result success(T value)
    {
        return Result(std::move(value));
    }

    [[nodiscard]] static Result failure(E error)
    {
        return Result(std::move(error));
    }

    [[nodiscard]] bool hasValue() const noexcept
    {
        return storage_.index() == 0;
    }

    [[nodiscard]] bool hasError() const noexcept
    {
        return storage_.index() == 1;
    }

    // True on success. Use `if (!result)` to handle the error path.
    [[nodiscard]] explicit operator bool() const noexcept
    {
        return hasValue();
    }

    T &value() &
    {
        requireValue();
        return std::get<0>(storage_);
    }

    const T &value() const &
    {
        requireValue();
        return std::get<0>(storage_);
    }

    T &&value() &&
    {
        requireValue();
        return std::get<0>(std::move(storage_));
    }

    E &error() &
    {
        requireError();
        return std::get<1>(storage_);
    }

    const E &error() const &
    {
        requireError();
        return std::get<1>(storage_);
    }

    E &&error() &&
    {
        requireError();
        return std::get<1>(std::move(storage_));
    }

    // Returns the contained value, or the supplied fallback when the Result
    // holds an error. The fallback is a value, not a callback.
    template <typename U> T valueOr(U &&fallback) const &
    {
        return hasValue() ? std::get<0>(storage_)
                          : static_cast<T>(std::forward<U>(fallback));
    }

    template <typename U> T valueOr(U &&fallback) &&
    {
        return hasValue() ? std::get<0>(std::move(storage_))
                          : static_cast<T>(std::forward<U>(fallback));
    }

private:
    void requireValue() const
    {
        if (!hasValue())
        {
            throw BadResultAccess();
        }
    }

    void requireError() const
    {
        if (!hasError())
        {
            throw BadResultAccess();
        }
    }

    std::variant<T, E> storage_;
};

// Result specialization for operations that succeed without producing a value.
// A default-constructed Result is a success.
template <typename E> class [[nodiscard]] Result<void, E>
{
public:
    using value_type = void;
    using error_type = E;

    Result() = default;

    Result(E error) : error_(std::move(error))
    {
    }

    Result(const Result &) = default;
    Result(Result &&) = default;
    Result &operator=(const Result &) = default;
    Result &operator=(Result &&) = default;
    ~Result() = default;

    [[nodiscard]] static Result success()
    {
        return Result();
    }

    [[nodiscard]] static Result failure(E error)
    {
        return Result(std::move(error));
    }

    [[nodiscard]] bool hasValue() const noexcept
    {
        return !error_.has_value();
    }

    [[nodiscard]] bool hasError() const noexcept
    {
        return error_.has_value();
    }

    [[nodiscard]] explicit operator bool() const noexcept
    {
        return hasValue();
    }

    void value() const
    {
        if (!hasValue())
        {
            throw BadResultAccess();
        }
    }

    E &error() &
    {
        requireError();
        return *error_;
    }

    const E &error() const &
    {
        requireError();
        return *error_;
    }

    E &&error() &&
    {
        requireError();
        return std::move(*error_);
    }

private:
    void requireError() const
    {
        if (!hasError())
        {
            throw BadResultAccess();
        }
    }

    std::optional<E> error_;
};

} // namespace keymist::core::errors
