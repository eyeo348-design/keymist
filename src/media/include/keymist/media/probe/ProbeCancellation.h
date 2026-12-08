#pragma once

#include <atomic>
#include <memory>

namespace keymist::media::probe
{

// A copyable, thread-safe cancellation observation. A default token can never
// be cancelled. Tokens keep the shared flag alive even after the source is
// destroyed, so a worker may safely hold one.
class ProbeCancellationToken final
{
public:
    ProbeCancellationToken() = default;

    [[nodiscard]] bool canBeCancelled() const noexcept
    {
        return flag_ != nullptr;
    }

    [[nodiscard]] bool isCancellationRequested() const noexcept
    {
        return flag_ != nullptr &&
               flag_->load(std::memory_order_acquire);
    }

private:
    friend class ProbeCancellationSource;

    explicit ProbeCancellationToken(std::shared_ptr<std::atomic<bool>> flag)
        : flag_(std::move(flag))
    {
    }

    std::shared_ptr<std::atomic<bool>> flag_;
};

// The write side of a cancellation token. The service owns one source per task.
// Cancellation is one-way and idempotent.
class ProbeCancellationSource final
{
public:
    ProbeCancellationSource()
        : flag_(std::make_shared<std::atomic<bool>>(false))
    {
    }

    [[nodiscard]] ProbeCancellationToken token() const noexcept
    {
        return ProbeCancellationToken(flag_);
    }

    void cancel() noexcept
    {
        flag_->store(true, std::memory_order_release);
    }

    [[nodiscard]] bool isCancellationRequested() const noexcept
    {
        return flag_->load(std::memory_order_acquire);
    }

private:
    std::shared_ptr<std::atomic<bool>> flag_;
};

} // namespace keymist::media::probe
