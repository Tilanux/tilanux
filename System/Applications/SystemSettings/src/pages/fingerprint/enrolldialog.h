// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause

#pragma once

#include <memory>
#include <string>

#include "base/signal.h"
#include "tilanux/fprint/fingerprint_reader.h"
#include "widgets/formdialog.h"

namespace tilanux::ui {
class Animation;
class DialogButton;
class Label;
class RowLayout;
}

namespace settings {

class FingerprintView;

// Records one fingerprint: a print that fills in as the finger is placed on
// the sensor again and again, and what to do next under it. It opens on an
// enrollment that has started, and closes at once when polkit was refused.
// Cancel (or Escape) closes it and stops the enrollment.
class EnrollDialog : public FormDialog
{
public:
    EnrollDialog(SettingsWindow& parent, tilanux::fprint::Reader& reader,
                 std::unique_ptr<tilanux::fprint::Enrollment> enrollment);
    ~EnrollDialog() override;

private:
    void watch();
    void update();
    void tryAgain();
    void showAction(bool show);

    tilanux::fprint::Reader& m_reader;
    std::unique_ptr<tilanux::fprint::Enrollment> m_enrollment;
    tilanux::base::Subscription m_changed;
    FingerprintView* m_print;
    tilanux::ui::Label* m_title;
    tilanux::ui::Label* m_detail;
    tilanux::ui::RowLayout* m_buttons;
    std::unique_ptr<tilanux::ui::Animation> m_fade;
    tilanux::ui::DialogButton* m_cancel;
    tilanux::ui::DialogButton* m_action;
};

} // namespace settings
