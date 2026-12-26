#pragma once

// A lightweight, service-owned backend registry.
//
// It is deliberately not a global and not a singleton: an application or service
// creates one instance and owns it. Registration and lookup are thread-safe, but
// callers must not mutate a registered backend concurrently with use.
//
// Selection is explicit and deterministic: an identifier must be registered
// before it can be selected, and the default never changes on its own. An
// explicitly selected backend is never silently replaced.

#include "keymist/media/backend/MediaBackend.h"

#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace keymist::media::backend
{

class MediaBackendRegistry final
{
public:
    MediaBackendRegistry() = default;
    ~MediaBackendRegistry();

    MediaBackendRegistry(const MediaBackendRegistry &) = delete;
    MediaBackendRegistry &operator=(const MediaBackendRegistry &) = delete;
    MediaBackendRegistry(MediaBackendRegistry &&) = delete;
    MediaBackendRegistry &operator=(MediaBackendRegistry &&) = delete;

    // Registers a backend. The registry takes ownership. Returns the registered
    // identifier, or nullopt when the identifier is already registered.
    [[nodiscard]] std::optional<std::string>
    registerBackend(std::unique_ptr<MediaBackend> backend);

    // Returns the identifiers of all registered backends, in registration order.
    [[nodiscard]] std::vector<std::string>
    backendIdentifiers() const noexcept;

    // Returns true when an identifier is registered.
    [[nodiscard]] bool hasBackend(std::string_view identifier) const noexcept;

    // Returns the backend for identifier, or nullptr when absent. The registry
    // retains ownership; do not delete the returned pointer.
    [[nodiscard]] MediaBackend *findBackend(std::string_view identifier) noexcept;

    // Returns the currently selected default backend, or nullptr when none is
    // selected.
    [[nodiscard]] MediaBackend *defaultBackend() const noexcept;

    // Selects the backend with identifier as the default. Returns false when no
    // such backend is registered.
    bool setDefaultBackend(std::string_view identifier) noexcept;

    // Clears the default selection.
    void clearDefaultBackend() noexcept;

private:
    struct BackendEntry final
    {
        std::unique_ptr<MediaBackend> backend;
        bool isDefault = false;
    };

    mutable std::mutex mutex_;
    std::vector<BackendEntry> backends_;
    std::size_t defaultIndex_ = static_cast<std::size_t>(-1);
};

} // namespace keymist::media::backend
