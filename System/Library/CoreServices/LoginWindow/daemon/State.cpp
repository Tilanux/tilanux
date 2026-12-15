// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com> and Cutefish contributors
// SPDX-License-Identifier: BSD-3-Clause

#include "State.h"

#include "base/Settings.h"

namespace dm {

State::State(std::string path)
    : m_path(std::move(path))
{
}

void State::remember(const std::string &user, const std::string &session)
{
    // Writing creates the directory as well.
    tilanux::base::Settings settings(m_path);
    settings.setValue("Last/User", user);
    settings.setValue("Sessions/" + user, session);
    settings.sync();
}

} // namespace dm
