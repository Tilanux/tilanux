// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com>
// SPDX-License-Identifier: BSD-3-Clause
//
// Modifications: Copyright (c) 2026 Asaad Khan. All rights reserved.
// See LICENSE and NOTICE at the repository root.

#pragma once

#include "core/launcher.h"
#include "core/common.h"
#include "ui/dialog_window.h"
#include "ui/window.h"

#include <functional>
#include <string>
#include <vector>

namespace tilanux::ui {
class CheckBox;
class ListView;
}

namespace fm {

// The applications for a file, the default
// first, to open it with once or from now on.
class OpenWithDialog : public ui::Panel
{
public:
    OpenWithDialog(std::string path, std::string mimeType);

    // The application chosen and Set as default stay.
    void retranslate() override;

    std::function<void()> onDone;

private:
    std::unique_ptr<ui::View> createContent();
    void openApplication();
    void done();

    std::string m_path;
    std::string m_mimeType;
    std::vector<launcher::Application> m_applications;
    int m_current = 0;
    ui::ListView* m_list = nullptr;
    ui::CheckBox* m_default = nullptr;
};

} // namespace fm
