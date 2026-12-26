// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

// The installer's pages in its longer translations, at the assistant's
// minimum window and at fractional scales: no label's text is clipped, every
// page's content stays inside it, and the navigation buttons stay whole,
// inside the window and apart. The layout dump marks a clipped label.

#include "InstallationClient.h"
#include "InstallerWindow.h"
#include "pages/Pages.h"
#include "pages/PartitionPage.h"

#include "base/File.h"
#include "base/I18n.h"
#include "contracts/InstallationRequest.h"
#include "contracts/PartitionPlan.h"
#include "ui/Application.h"
#include "ui/AssistantFrame.h"
#include "ui/AssistantMetrics.h"
#include "ui/DialogWindow.h"
#include "ui/Label.h"
#include "ui/ScrollView.h"

#include <gtest/gtest.h>
#include <libintl.h>

#include <filesystem>
#include <functional>
#include <string>
#include <typeinfo>
#include <utility>
#include <vector>

using namespace tilanux;
using tilanux::ui::AssistantFrame;
using tilanux::ui::AssistantPage;

namespace {

// The assistant's minimum window, and its size on a typical display.
constexpr ui::SizeF kWindowSizes[] = {{520, 360}, {ui::assistant::kWindowWidth, ui::assistant::kWindowHeight}};
constexpr double kScales[] = {1, 1.25, 1.5, 1.75};
constexpr uint64_t kGB = 1'000'000'000;

// The catalog the build made for the language, where gettext looks for it:
// <directory>/<language>/LC_MESSAGES/<domain>.mo.
class BuiltCatalog
{
public:
    explicit BuiltCatalog(const std::string& language)
        : m_directory(std::filesystem::temp_directory_path().string(), "installer-catalogs")
    {
        const std::filesystem::path built =
                std::filesystem::path(INSTALLER_CATALOGS) / language / "tilanux-installer.mo";
        if (!m_directory.isValid() || !std::filesystem::exists(built))
            return;
        const std::filesystem::path folder = std::filesystem::path(m_directory.path()) / language / "LC_MESSAGES";
        std::filesystem::create_directories(folder);
        std::filesystem::create_symlink(built, folder / "tilanux-installer.mo");
        i18n::setDomain("tilanux-installer");
        bindtextdomain("tilanux-installer", m_directory.path().c_str());
        m_bound = true;
    }

    bool isBound() const { return m_bound; }

private:
    base::file::TemporaryDirectory m_directory;
    bool m_bound = false;
};

std::string describe(const ui::RectF& rect)
{
    return std::to_string(rect.x) + "," + std::to_string(rect.y) + " " + std::to_string(rect.width) + "x"
            + std::to_string(rect.height);
}

// The layout dump's lines of labels whose text does not fit them.
std::string clippedLines(const std::string& dump)
{
    std::string clipped;
    for (size_t start = 0; start < dump.size();) {
        const size_t end = dump.find('\n', start);
        const std::string line = dump.substr(start, end - start);
        if (line.ends_with(" clipped"))
            clipped += line + "\n";
        start = end == std::string::npos ? dump.size() : end + 1;
    }
    return clipped;
}

// Every shown view under `view` lies inside its parent, but for a scroll
// view's content and bars, which scroll.
void expectInsideParents(const ui::View& view, double scale, const std::string& state)
{
    const double tolerance = 0.5 / scale;
    const ui::RectF bounds = view.geometry();
    for (const auto& owned : view.children()) {
        const ui::View& child = *owned;
        if (!child.isVisible())
            continue;
        const ui::RectF box = child.geometry();
        if (!dynamic_cast<const ui::ScrollView*>(&view))
            EXPECT_TRUE(box.x >= -tolerance && box.y >= -tolerance && box.right() <= bounds.width + tolerance
                        && box.bottom() <= bounds.height + tolerance)
                    << state << ": a " << typeid(child).name() << " at " << describe(box) << " leaves its "
                    << typeid(view).name() << " of " << describe(bounds);
        expectInsideParents(child, scale, state);
    }
}

bool showsTextStartingWith(const ui::View& view, const std::string& prefix)
{
    if (!view.isVisible())
        return false;
    if (const auto* label = dynamic_cast<const ui::Label*>(&view); label && label->text().starts_with(prefix))
        return true;
    for (const auto& child : view.children()) {
        if (showsTextStartingWith(*child, prefix))
            return true;
    }
    return false;
}

// A disk shared with Windows: its EFI system partition, the reserved
// partition, Windows itself and a Linux data partition, then free space.
installer::DiskLayout windowsLayout()
{
    using installer::kMiB;
    installer::DiskLayout layout;
    layout.disk = "/dev/nvme0n1";
    layout.size = 1'000'204'886'016;
    layout.table = "gpt";
    layout.snapshot = "layout";
    layout.partitions = {
            {1, "/dev/nvme0n1p1", kMiB, 260 * kMiB, "c12a7328-f81f-11d2-ba4b-00a0c93ec93b", "vfat", "SYSTEM"},
            {2, "/dev/nvme0n1p2", 261 * kMiB, 16 * kMiB, "e3c9e316-0b5c-4db8-817d-f92df00215ae", "", ""},
            {3, "/dev/nvme0n1p3", 277 * kMiB, 400 * kGB, "ebd0a0a2-b9e5-4433-87c0-68b6b72699c7", "ntfs", "Windows"},
            {4, "/dev/nvme0n1p4", 277 * kMiB + 400 * kGB, 100 * kGB, "0fc63daf-8483-4772-8e79-3d69d8477de4", "ext4",
             "Daten"},
    };
    return layout;
}

class InstallerPageLayout : public testing::TestWithParam<const char*>
{
};

} // namespace

TEST_P(InstallerPageLayout, TranslatedTextFitsEveryPage)
{
    int argc = 1;
    char name[] = "installer-tests";
    char* argv[] = {name, nullptr};
    ui::Application app(argc, argv, ui::Application::Platform::Headless);
    const std::string language = GetParam();
    const BuiltCatalog catalog(language);
    ASSERT_TRUE(catalog.isBound()) << "no " << language << " catalog under " << INSTALLER_CATALOGS;
    app.setLanguageEnvironment({{"LANG", "en_US.UTF-8"}, {"LANGUAGE", language}});
    ASSERT_STRNE(i18n::tr("Ready to Install"), "Ready to Install")
            << "the " << language << " catalog is not in use; is en_US.UTF-8 missing?";

    // The automatic layout, and one made by hand that rules system
    // snapshots out: /boot on a partition of its own.
    const installer::DiskLayout layout = windowsLayout();
    installer::PartitionPlan plan(layout);
    ASSERT_TRUE(plan.assign(0, "/boot/efi", false, {}));
    ASSERT_TRUE(plan.assign(3, "/home", true, "ext4"));
    ASSERT_TRUE(plan.add(plan.freeRegions().front().start, 60 * kGB, "/", "btrfs"));
    ASSERT_TRUE(plan.add(plan.freeRegions().front().start, 2 * kGB, "/boot", "ext4"));
    ASSERT_EQ(plan.recoveryObstacle(), installer::RecoveryObstacle::SeparateBoot);
    const DiskInfo destination {"/dev/nvme0n1", "Samsung SSD 980 PRO 1TB", layout.size, false, "snapshot"};
    const DiskInfo longModel {"/dev/nvme1n1", "WD_BLACK SN850X HS 4000GB NVMe SSD Drive", 4'000'787'030'016, false,
                              "snapshot"};
    const std::vector<DiskInfo> tiles {
            destination,
            {"/dev/sda", "Kingston DataTraveler 3.0", 61'530'439'680, true, "snapshot"},
            // Too small for the automatic layout, large enough by hand.
            {"/dev/sdb", "SanDisk Ultra", 15'931'539'456, true, "snapshot"},
    };
    const std::vector<DiskInfo> unusable {
            destination,
            // Too small to install on.
            {"/dev/sdc", "Flash Disk", 8'004'304'896, true, "snapshot"},
            // One the service does not offer.
            {"/dev/sdd", "Multi-Card Reader", 31'914'983'424, true, {}},
    };
    std::vector<DiskInfo> many;
    for (char letter = 'a'; letter <= 'f'; ++letter)
        many.push_back({std::string("/dev/sd") + letter, "ST4000VN008-2DR166", 4'000'787'030'016, false, "snapshot"});

    InstallationClient backend(nullptr);
    InstallerWindow window(backend);
    ui::Window& surface = window.window();
    auto& frame = dynamic_cast<AssistantFrame&>(*surface.contentView());
    surface.show();
    using Step = InstallerWindow::Step;
    const std::vector<std::pair<std::string, std::function<void()>>> states {
            {"language", [&] { window.showStep(Step::Language); }},
            {"utilities", [&] { window.showStep(Step::Utilities); }},
            {"disk tiles",
             [&] {
                 window.showStep(Step::Disk);
                 window.diskPage()->setDisks(tiles, destination);
             }},
            {"disk limits",
             [&] {
                 window.showStep(Step::Disk);
                 window.diskPage()->setDisks(unusable, destination);
             }},
            {"disk list",
             [&] {
                 window.showStep(Step::Disk);
                 window.diskPage()->setDisks(many, many[1]);
             }},
            {"disk none",
             [&] {
                 window.showStep(Step::Disk);
                 window.diskPage()->setDisks({});
             }},
            {"disk error",
             [&] {
                 window.showStep(Step::Disk);
                 window.diskPage()->setError(i18n::tr("The system bus cannot be reached."));
             }},
            {"partition",
             [&] {
                 window.showStep(Step::Partition);
                 window.partitionPage()->setLayout(layout, {"btrfs", "ext4", "xfs", "vfat", "swap"});
                 window.partitionPage()->setPlanForCapture(plan);
                 window.partitionPage()->select(3);
             }},
            {"partition error",
             [&] {
                 window.showStep(Step::Partition);
                 window.partitionPage()->setError("sfdisk: cannot open /dev/nvme0n1: Device or resource busy");
             }},
            {"summary",
             [&] {
                 window.summaryPage()->setSummary(longModel, nullptr);
                 window.showStep(Step::Summary);
             }},
            {"summary without snapshots",
             [&] {
                 window.summaryPage()->setSummary(destination, &plan);
                 window.showStep(Step::Summary);
             }},
            {"progress",
             [&] {
                 window.progressPage()->setDestination(destination.path);
                 window.progressPage()->setProgress(installer::kStageCopy, 0.42);
                 window.showStep(Step::Progress);
             }},
            {"result failed",
             [&] {
                 backend.onFinished(false, "grub-install exited with status 1.\n"
                                           "grub-install: error: cannot find EFI directory.");
             }},
    };
    for (const ui::SizeF size : kWindowSizes) {
        for (const double scale : kScales) {
            surface.setScale(scale);
            for (const auto& [stateName, prepare] : states) {
                const std::string state = language + " " + stateName + " at " + std::to_string(int(size.width)) + "x"
                        + std::to_string(int(size.height)) + ", scale " + std::to_string(scale);
                prepare();
                // Showing a step may fit the window to it.
                surface.resize(size);
                surface.grab();
                const std::string dump = surface.layoutDump();
                EXPECT_EQ(clippedLines(dump), "") << state << "\n" << dump;

                std::vector<ui::RectF> occupied;
                for (const ui::DialogButton* button : {frame.primary, frame.back, frame.other}) {
                    if (!button->isVisible())
                        continue;
                    const ui::RectF box = button->geometry();
                    EXPECT_GE(box.width, button->sizeHint().width) << state;
                    EXPECT_TRUE(box.x >= 0 && box.y >= 0 && box.right() <= size.width && box.bottom() <= size.height)
                            << state << ": a button at " << describe(box);
                    for (const ui::RectF& other : occupied)
                        EXPECT_TRUE(box.right() <= other.x || other.right() <= box.x || box.bottom() <= other.y
                                    || other.bottom() <= box.y)
                                << state << ": buttons at " << describe(box) << " and " << describe(other);
                    occupied.push_back(box);
                }

                const AssistantPage* page = nullptr;
                for (const auto& child : frame.pages->children()) {
                    if (child->isVisible())
                        page = dynamic_cast<const AssistantPage*>(child.get());
                }
                ASSERT_NE(page, nullptr) << state;
                EXPECT_LE(page->content()->geometry().bottom(), page->geometry().height + 0.5 / scale) << state;
                expectInsideParents(*page, scale, state);
                // The plan made by hand says why snapshots are unavailable.
                if (stateName == "summary without snapshots") {
                    EXPECT_TRUE(showsTextStartingWith(
                            *page, i18n::tr("System snapshots will not be available to undo a failed update.")))
                            << state;
                }
            }
        }
    }
    app.setLanguageEnvironment({{"LANGUAGE", ""}});
}

// The catalogs with the longest text, and one of another script.
INSTANTIATE_TEST_SUITE_P(Catalogs, InstallerPageLayout, testing::Values("de", "fr", "ja"),
                         [](const testing::TestParamInfo<const char*>& info) { return std::string(info.param); });
