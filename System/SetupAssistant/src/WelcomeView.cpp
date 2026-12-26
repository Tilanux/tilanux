// Copyright (c) 2026 Asaad Khan. All rights reserved.
// Part of Tilanux. See LICENSE and NOTICE at the repository root.

#include "WelcomeView.h"

#include "ui/Animation.h"
#include "ui/Label.h"

#include <algorithm>
#include <array>
#include <chrono>
#include <string>

namespace tilanux::setup {

namespace {

// One for each language family the offered-language catalog lists.
constexpr std::array<std::string_view, 12> kGreetings {
        "Welcome",  "Bienvenido", "Bem-vindo", "Bienvenue",  "Willkommen", "Добро пожаловать",
        "ようこそ", "환영합니다", "Benvenuto", "Hoş geldiniz", "Xin chào",  "欢迎",
};

constexpr std::chrono::milliseconds kWordDuration {1100};
// The part of a word's time spent fading in, and as much fading out.
constexpr double kFade = 0.25;
constexpr double kFontSize = 44;

} // namespace

std::span<const std::string_view> welcomeGreetings()
{
    return kGreetings;
}

WelcomeView::WelcomeView(ui::Window* window, bool reduceMotion)
    : m_reduceMotion(reduceMotion)
    , m_animation(std::make_unique<ui::Animation>(window))
{
    m_greeting = addChild<ui::Label>();
    m_greeting->setFontSize(kFontSize);
    m_greeting->setWeight(600);
    m_greeting->setTextAlignment(ui::Label::TextAlignment::Center);
    m_greeting->setVerticallyCentered(true);
    m_animation->setDuration(kWordDuration);
    m_animation->setEasing(ui::Animation::Easing::Linear);
    // Set once: they run from the animation, which show() restarts.
    m_animation->onUpdate = [this](double value) {
        if (!m_reduceMotion)
            m_greeting->setOpacity(std::clamp(std::min(value, 1 - value) / kFade, 0.0, 1.0));
    };
    m_animation->onFinished = [this] {
        if (m_index + 1 < kGreetings.size()) {
            show(m_index + 1);
            return;
        }
        if (onFinished)
            onFinished();
    };
}

WelcomeView::~WelcomeView()
{
    m_animation->stop();
    m_animation->onUpdate = {};
    m_animation->onFinished = {};
    onFinished = {};
}

void WelcomeView::start()
{
    show(0);
}

bool WelcomeView::isRunning() const
{
    return m_animation->isRunning();
}

void WelcomeView::show(size_t index)
{
    m_index = index;
    m_greeting->setText(std::string(kGreetings[index]));
    m_greeting->setOpacity(m_reduceMotion ? 1 : 0);
    m_animation->start();
}

void WelcomeView::layout()
{
    m_greeting->setGeometry(localRect());
}

} // namespace tilanux::setup
