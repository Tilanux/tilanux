// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#pragma once

#include <functional>
#include <memory>
#include <span>
#include <string_view>

#include "ui/View.h"

namespace tilanux::ui {
class Animation;
class Label;
class Window;
}

namespace tilanux::setup {

// The words the welcome shows, one after another, each in its own
// language. Never translated: every word is already in the language it
// greets in.
std::span<const std::string_view> welcomeGreetings();

// The animated multilingual welcome shown once setup completed
// (Requirement 13.10). It runs on its own, from the window's frames: it
// neither waits for a configuration operation nor reports one (13.11).
// With reduced motion the words change without fading.
class WelcomeView : public ui::View
{
public:
    WelcomeView(ui::Window* window, bool reduceMotion);
    ~WelcomeView() override;

    // Shows every greeting once, then runs onFinished.
    void start();
    bool isRunning() const;
    std::function<void()> onFinished;

protected:
    void layout() override;

private:
    void show(size_t index);

    const bool m_reduceMotion;
    ui::Label* m_greeting;
    std::unique_ptr<ui::Animation> m_animation;
    size_t m_index = 0;
};

} // namespace tilanux::setup
