#pragma once

#include <QApplication>
#include <QTranslator>

#include <memory>

namespace keymist::ui
{

enum class Language
{
    English,
    Arabic,
};

// Owns the active Qt translator and application layout direction.
//
// The composition root creates one instance and keeps it alive for the
// application lifetime. Arabic uses an embedded QTranslator catalog, so no
// generated .qm file or lrelease step is required at build time. Switching
// mirrors the interface through Qt's standard right-to-left layout direction;
// English removes the translator and restores left-to-right layout.
class Localization final
{
public:
    explicit Localization(QApplication &application);
    ~Localization();

    Localization(const Localization &) = delete;
    Localization &operator=(const Localization &) = delete;
    Localization(Localization &&) = delete;
    Localization &operator=(Localization &&) = delete;

    // Changes language and layout direction. Switching to Arabic cannot fail
    // because the catalog is compiled into the library; English always
    // succeeds. The previous state is replaced only after validation.
    [[nodiscard]] bool setLanguage(Language language);

    [[nodiscard]] Language language() const noexcept
    {
        return language_;
    }

    [[nodiscard]] bool isRightToLeft() const noexcept
    {
        return isRightToLeft(language_);
    }

    [[nodiscard]] static bool isRightToLeft(Language language) noexcept
    {
        return language == Language::Arabic;
    }

    [[nodiscard]] bool hasTranslator() const noexcept
    {
        return translator_ != nullptr;
    }

private:
    QApplication *application_ = nullptr;
    std::unique_ptr<QTranslator> translator_;
    Language language_ = Language::English;
};

} // namespace keymist::ui
