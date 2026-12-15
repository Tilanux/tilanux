// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com> and Cutefish contributors
// SPDX-License-Identifier: BSD-3-Clause

#ifndef PLATFORMTHEME_H
#define PLATFORMTHEME_H

#include <QPalette>
#include <QtGlobal>

#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
#include <private/qgenericunixtheme_p.h>
#else
#include <private/qgenericunixthemes_p.h>
#endif
#include "HintSettings.h"

class PlatformTheme : public QObject, public QGenericUnixTheme
{
    Q_OBJECT

public:
    PlatformTheme();
    ~PlatformTheme() override;

    QVariant themeHint(ThemeHint hint) const override;
    Qt::ColorScheme colorScheme() const override;
    const QPalette *palette(Palette type = SystemPalette) const override;
    const QFont *font(Font type) const override;

    bool usePlatformNativeDialog(DialogType type) const override;
    QPlatformDialogHelper *createPlatformDialogHelper(DialogType type) const override;

private:
    void onFontChanged();
    void onIconThemeChanged();

private:
    HintsSettings *m_hints;
    // Rebuilt whenever the appearance's palette inputs change, so a live
    // accent or mode change reaches every Qt application.
    mutable QPalette m_lightPalette;
    mutable QPalette m_darkPalette;
    mutable qint64 m_paletteGeneration = -1;
};

#endif // PLATFORMTHEME_H
