#include "keymist/media/backend/MediaBackendRegistry.h"

namespace keymist::media::backend
{

MediaBackendRegistry::~MediaBackendRegistry() = default;

std::optional<std::string>
MediaBackendRegistry::registerBackend(std::unique_ptr<MediaBackend> backend)
{
    if (backend == nullptr)
    {
        return std::nullopt;
    }

    const std::string identifier = std::string(backend->identifier());

    std::lock_guard<std::mutex> lock(mutex_);

    for (const BackendEntry &entry : backends_)
    {
        if (entry.backend != nullptr &&
            entry.backend->identifier() == identifier)
        {
            return std::nullopt;
        }
    }

    BackendEntry entry;
    entry.backend = std::move(backend);
    backends_.push_back(std::move(entry));

    // The first registered backend becomes the default when none is selected.
    if (defaultIndex_ == static_cast<std::size_t>(-1) && !backends_.empty())
    {
        backends_.front().isDefault = true;
        defaultIndex_ = 0;
    }

    return identifier;
}

std::vector<std::string>
MediaBackendRegistry::backendIdentifiers() const noexcept
{
    std::lock_guard<std::mutex> lock(mutex_);

    std::vector<std::string> identifiers;
    identifiers.reserve(backends_.size());
    for (const BackendEntry &entry : backends_)
    {
        if (entry.backend != nullptr)
        {
            identifiers.push_back(std::string(entry.backend->identifier()));
        }
    }
    return identifiers;
}

bool MediaBackendRegistry::hasBackend(std::string_view identifier) const
    noexcept
{
    std::lock_guard<std::mutex> lock(mutex_);

    for (const BackendEntry &entry : backends_)
    {
        if (entry.backend != nullptr &&
            entry.backend->identifier() == identifier)
        {
            return true;
        }
    }
    return false;
}

MediaBackend *MediaBackendRegistry::findBackend(
    std::string_view identifier) noexcept
{
    std::lock_guard<std::mutex> lock(mutex_);

    for (BackendEntry &entry : backends_)
    {
        if (entry.backend != nullptr &&
            entry.backend->identifier() == identifier)
        {
            return entry.backend.get();
        }
    }
    return nullptr;
}

MediaBackend *MediaBackendRegistry::defaultBackend() const noexcept
{
    std::lock_guard<std::mutex> lock(mutex_);

    if (defaultIndex_ == static_cast<std::size_t>(-1) ||
        defaultIndex_ >= backends_.size())
    {
        return nullptr;
    }
    return backends_[defaultIndex_].backend.get();
}

bool MediaBackendRegistry::setDefaultBackend(
    std::string_view identifier) noexcept
{
    std::lock_guard<std::mutex> lock(mutex_);

    std::size_t targetIndex = static_cast<std::size_t>(-1);
    for (std::size_t index = 0; index < backends_.size(); ++index)
    {
        if (backends_[index].backend != nullptr &&
            backends_[index].backend->identifier() == identifier)
        {
            targetIndex = index;
            break;
        }
    }

    if (targetIndex == static_cast<std::size_t>(-1))
    {
        return false;
    }

    if (defaultIndex_ != static_cast<std::size_t>(-1) &&
        defaultIndex_ < backends_.size())
    {
        backends_[defaultIndex_].isDefault = false;
    }

    backends_[targetIndex].isDefault = true;
    defaultIndex_ = targetIndex;
    return true;
}

void MediaBackendRegistry::clearDefaultBackend() noexcept
{
    std::lock_guard<std::mutex> lock(mutex_);

    if (defaultIndex_ != static_cast<std::size_t>(-1) &&
        defaultIndex_ < backends_.size())
    {
        backends_[defaultIndex_].isDefault = false;
    }
    defaultIndex_ = static_cast<std::size_t>(-1);
}

} // namespace keymist::media::backend
