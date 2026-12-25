#include "keymist/ui/Localization.h"

#include <QByteArray>
#include <QString>
#include <Qt>

#include <cstring>
#include <utility>

namespace
{

struct TranslationEntry
{
    const char *context;
    const char *source;
    const char16_t *translation;
};

// All entries use UTF-16 literals so the catalog is independent of the source
// file encoding on every supported compiler and platform.
constexpr TranslationEntry kTranslations[] = {
    // Main window chrome, header, and status bar.
    {"MainWindow", "&File", u"&ملف"},
    {"MainWindow", "&Edit", u"&تحرير"},
    {"MainWindow", "&View", u"&عرض"},
    {"MainWindow", "&Playback", u"&تشغيل"},
    {"MainWindow", "&Tools", u"&أدوات"},
    {"MainWindow", "&Help", u"&مساعدة"},
    {"MainWindow", "Open Recent", u"فتح الأخير"},
    {"MainWindow", "No recent projects", u"لا توجد مشاريع حديثة"},
    {"MainWindow", "Workspaces", u"مساحات العمل"},
    {"MainWindow", "Show/Hide Panels", u"إظهار/إخفاء اللوحات"},
    {"MainWindow", "Zoom Controls", u"عناصر التحكم في التكبير"},
    {"MainWindow", "Main Toolbar", u"شريط الأدوات الرئيسي"},
    {"MainWindow", "Main toolbar", u"شريط الأدوات الرئيسي"},
    {"MainWindow", "No Project", u"لا يوجد مشروع"},
    {"MainWindow", "Untitled Project", u"مشروع بدون عنوان"},
    {"MainWindow", "Project title", u"عنوان المشروع"},
    {"MainWindow", "%1 - Keymist", u"%1 - Keymist"},
    {"MainWindow", "Unsaved changes", u"تغييرات غير محفوظة"},
    {"MainWindow", "Project: %1", u"المشروع: %1"},
    {"MainWindow", "Project: %1 (unsaved changes)",
     u"المشروع: %1 (تغييرات غير محفوظة)"},
    {"MainWindow", "Ready", u"جاهز"},
    {"MainWindow", "No background operations", u"لا توجد عمليات خلفية"},
    {"MainWindow", "No notifications", u"لا توجد إشعارات"},
    {"MainWindow", "Application status", u"حالة التطبيق"},
    {"MainWindow", "Project status", u"حالة المشروع"},
    {"MainWindow", "Background operations", u"عمليات الخلفية"},
    {"MainWindow", "Notification area", u"منطقة الإشعارات"},
    {"MainWindow", "Workspace panels", u"لوحات مساحة العمل"},
    {"MainWindow", "The central panel is always visible.",
     u"اللوحة المركزية مرئية دائمًا."},
    {"MainWindow", "Workspace layout reset.",
     u"تمت إعادة تعيين تخطيط مساحة العمل."},
    {"MainWindow", "Keymist", u"Keymist"},

    // Workspace panel titles and placeholder descriptions.
    {"WorkspacePanels", "Media Library", u"مكتبة الوسائط"},
    {"WorkspacePanels",
     "Import and organize video, audio, and image assets. Media bins and "
     "clip metadata will appear here.",
     u"استيراد وتنظيم ملفات الفيديو والصوت والصور. ستظهر حزم الوسائط "
     u"وبيانات المقاطع هنا."},
    {"WorkspacePanels", "Preview Monitor", u"شاشة المعاينة"},
    {"WorkspacePanels",
     "Preview the current sequence and monitor playback output.",
     u"معاينة التسلسل الحالي ومراقبة مخرجات التشغيل."},
    {"WorkspacePanels", "Properties", u"الخصائص"},
    {"WorkspacePanels",
     "Inspect and edit the selected clip, track, or sequence.",
     u"فحص وتحرير المقطع أو المسار أو التسلسل المحدد."},
    {"WorkspacePanels", "Timeline", u"المخطط الزمني"},
    {"WorkspacePanels",
     "Arrange clips across tracks. Editing tools and the timeline ruler "
     "will appear here.",
     u"ترتيب المقاطع على المسارات. ستظهر أدوات التحرير ومسطرة المخطط "
     u"الزمني هنا."},

    // Command names and descriptions (metadata keeps the English source text).
    {"Commands", "Preferences...", u"التفضيلات..."},
    {"Commands", "Open application preferences.", u"فتح تفضيلات التطبيق."},
    {"Commands", "Exit", u"خروج"},
    {"Commands", "Close the main window and exit Keymist.",
     u"إغلاق النافذة الرئيسية والخروج من Keymist."},
    {"Commands", "New Project", u"مشروع جديد"},
    {"Commands", "Create a new Keymist project.",
     u"إنشاء مشروع Keymist جديد."},
    {"Commands", "Open Project", u"فتح مشروع"},
    {"Commands", "Open an existing Keymist project.",
     u"فتح مشروع Keymist موجود."},
    {"Commands", "Save", u"حفظ"},
    {"Commands", "Save the current project.", u"حفظ المشروع الحالي."},
    {"Commands", "Save As", u"حفظ باسم"},
    {"Commands", "Save the current project to a new file.",
     u"حفظ المشروع الحالي في ملف جديد."},
    {"Commands", "Project Settings", u"إعدادات المشروع"},
    {"Commands", "Edit settings for the current project.",
     u"تعديل إعدادات المشروع الحالي."},
    {"Commands", "Close Project", u"إغلاق المشروع"},
    {"Commands", "Close the current project.", u"إغلاق المشروع الحالي."},
    {"Commands", "Undo", u"تراجع"},
    {"Commands", "Undo the last editing operation.",
     u"التراجع عن آخر عملية تحرير."},
    {"Commands", "Redo", u"إعادة"},
    {"Commands", "Redo the last undone editing operation.",
     u"إعادة آخر عملية تحرير تم التراجع عنها."},
    {"Commands", "Cut", u"قص"},
    {"Commands", "Cut the selected items to the clipboard.",
     u"قص العناصر المحددة إلى الحافظة."},
    {"Commands", "Copy", u"نسخ"},
    {"Commands", "Copy the selected items to the clipboard.",
     u"نسخ العناصر المحددة إلى الحافظة."},
    {"Commands", "Paste", u"لصق"},
    {"Commands", "Paste items from the clipboard.",
     u"لصق العناصر من الحافظة."},
    {"Commands", "Duplicate", u"تكرار"},
    {"Commands", "Create a copy of the selected items.",
     u"إنشاء نسخة من العناصر المحددة."},
    {"Commands", "Delete", u"حذف"},
    {"Commands", "Delete the selected items.", u"حذف العناصر المحددة."},
    {"Commands", "Default Workspace", u"مساحة العمل الافتراضية"},
    {"Commands", "Switch to the default workspace layout.",
     u"التبديل إلى تخطيط مساحة العمل الافتراضي."},
    {"Commands", "Reset Workspace", u"إعادة تعيين مساحة العمل"},
    {"Commands",
     "Restore the default panel arrangement and reopen closed panels.",
     u"استعادة ترتيب اللوحات الافتراضي وإعادة فتح اللوحات المغلقة."},
    {"Commands", "Zoom In", u"تكبير"},
    {"Commands", "Zoom in on the preview.", u"تكبير المعاينة."},
    {"Commands", "Zoom Out", u"تصغير"},
    {"Commands", "Zoom out of the preview.", u"تصغير المعاينة."},
    {"Commands", "Reset Zoom", u"إعادة تعيين التكبير"},
    {"Commands", "Return the preview to its default zoom level.",
     u"إعادة المعاينة إلى مستوى التكبير الافتراضي."},
    {"Commands", "Play/Pause", u"تشغيل/إيقاف مؤقت"},
    {"Commands", "Start or pause playback.",
     u"بدء التشغيل أو الإيقاف المؤقت."},
    {"Commands", "Stop", u"إيقاف"},
    {"Commands", "Stop playback and return to the start.",
     u"إيقاف التشغيل والعودة إلى البداية."},
    {"Commands", "Previous Frame", u"الإطار السابق"},
    {"Commands", "Move to the previous frame.",
     u"الانتقال إلى الإطار السابق."},
    {"Commands", "Next Frame", u"الإطار التالي"},
    {"Commands", "Move to the next frame.",
     u"الانتقال إلى الإطار التالي."},
    {"Commands", "Selection Tool", u"أداة التحديد"},
    {"Commands", "Select clips and timeline items.",
     u"تحديد المقاطع وعناصر المخطط الزمني."},
    {"Commands", "Move Tool", u"أداة النقل"},
    {"Commands", "Move selected clips along the timeline.",
     u"نقل المقاطع المحددة على المخطط الزمني."},
    {"Commands", "Trim Tool", u"أداة التشذيب"},
    {"Commands", "Trim the edges of a selected clip.",
     u"تشذيب حواف المقطع المحدد."},
    {"Commands", "Split Tool", u"أداة التقسيم"},
    {"Commands", "Split a clip at the playhead.",
     u"تقسيم المقطع عند مؤشر التشغيل."},
    {"Commands", "Documentation", u"التوثيق"},
    {"Commands", "Open the Keymist documentation.",
     u"فتح توثيق Keymist."},
    {"Commands", "Keyboard Shortcuts", u"اختصارات لوحة المفاتيح"},
    {"Commands", "Show the keyboard shortcut reference.",
     u"عرض مرجع اختصارات لوحة المفاتيح."},
    {"Commands", "Report an Issue", u"الإبلاغ عن مشكلة"},
    {"Commands", "Open the issue tracker to report a problem.",
     u"فتح متتبع المشكلات للإبلاغ عن مشكلة."},
    {"Commands", "About Keymist", u"حول Keymist"},
    {"Commands", "Show information about Keymist.",
     u"عرض معلومات حول Keymist."},
    {"Commands", "This feature is not available in this version of Keymist.",
     u"هذه الميزة غير متاحة في هذا الإصدار من Keymist."},
    {"Commands", "The workspace is not available yet.",
     u"مساحة العمل غير متاحة بعد."},
    {"Commands",
     "Application settings are unavailable because no configuration "
     "directory could be resolved.",
     u"إعدادات التطبيق غير متاحة لتعذر تحديد دليل الإعدادات."},
    {"Commands", "Media Library", u"مكتبة الوسائط"},
    {"Commands", "Show or hide the Media Library panel.",
     u"إظهار أو إخفاء لوحة مكتبة الوسائط."},
    {"Commands", "Properties", u"الخصائص"},
    {"Commands", "Show or hide the Properties panel.",
     u"إظهار أو إخفاء لوحة الخصائص."},
    {"Commands", "Timeline", u"المخطط الزمني"},
    {"Commands", "Show or hide the Timeline panel.",
     u"إظهار أو إخفاء لوحة المخطط الزمني."},
    {"Commands", "Keymist version: %1", u"إصدار Keymist: %1"},
    {"Commands", "Qt version: %1", u"إصدار Qt: %1"},
    {"Commands", "Build type: %1", u"نوع البناء: %1"},
    {"Commands", "Commit: %1", u"الالتزام: %1"},
};

class ArabicTranslator final : public QTranslator
{
public:
    QString translate(const char *context, const char *sourceText,
                      const char *disambiguation, int n) const override
    {
        Q_UNUSED(disambiguation);
        Q_UNUSED(n);

        if (context == nullptr || sourceText == nullptr)
        {
            return {};
        }

        for (const TranslationEntry &entry : kTranslations)
        {
            if (std::strcmp(context, entry.context) == 0 &&
                std::strcmp(sourceText, entry.source) == 0)
            {
                return QString::fromUtf16(entry.translation);
            }
        }

        return {};
    }

    bool isEmpty() const override
    {
        return false;
    }
};

} // namespace

namespace keymist::ui
{

Localization::Localization(QApplication &application)
    : application_(&application)
{
}

Localization::~Localization()
{
    if (application_ == nullptr)
    {
        return;
    }

    if (translator_)
    {
        application_->removeTranslator(translator_.get());
        translator_.reset();
    }

    application_->setLayoutDirection(Qt::LeftToRight);
}

bool Localization::setLanguage(Language language)
{
    if (application_ == nullptr)
    {
        return false;
    }

    if (language == language_)
    {
        return true;
    }

    if (language == Language::English)
    {
        if (translator_)
        {
            application_->removeTranslator(translator_.get());
            translator_.reset();
        }

        language_ = Language::English;
        application_->setLayoutDirection(Qt::LeftToRight);
        return true;
    }

    auto translator = std::make_unique<ArabicTranslator>();
    application_->installTranslator(translator.get());

    if (translator_)
    {
        application_->removeTranslator(translator_.get());
    }

    translator_ = std::move(translator);
    language_ = Language::Arabic;
    application_->setLayoutDirection(Qt::RightToLeft);
    return true;
}

} // namespace keymist::ui
