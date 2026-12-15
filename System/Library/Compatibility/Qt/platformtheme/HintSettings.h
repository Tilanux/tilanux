// SPDX-FileCopyrightText: 2026 Reion Wong <reionwong@gmail.com> and Cutefish contributors
// SPDX-License-Identifier: BSD-3-Clause

#ifndef HINTSSETTINGS_H
#define HINTSSETTINGS_H

#include <QColor>
#include <QFileSystemWatcher>
#include <QHash>
#include <QObject>
#include <QSettings>
#include <QVariant>

#include <qpa/qplatformtheme.h>

class HintsSettings : public QObject
{
    Q_OBJECT

public:
    explicit HintsSettings(QObject *parent = nullptr);
    ~HintsSettings() override;

    QStringList xdgIconThemePaths() const;

    inline QVariant hint(QPlatformTheme::ThemeHint hint) const { return m_hints[hint]; }

    QString systemFont() const;
    QString systemFixedFont() const;
    qreal systemFontPointSize() const;

    bool darkMode();

    // The appearance's accent for the current mode, and the ink that reads
    // on it. Tilanux Silver lightens in the dark appearance and takes dark
    // ink on it, so both follow the mode.
    QColor accentColor();
    QColor accentInk();

    // Counts the changes that decide the palette (the mode and the accent),
    // so a palette cache knows when to rebuild.
    qint64 paletteGeneration() const { return m_paletteGeneration; }

public Q_SLOTS:
    void lazyInit();
    void updateCursorHints();
    void updateIconTheme();

Q_SIGNALS:
    void systemFontChanged(QString font);
    void systemFixedFontChanged(QString fixedFont);
    void systemFontPointSizeChanged(qreal systemFontPointSize);
    void iconThemeChanged();
    void cursorThemeChanged();
    void darkModeChanged(bool darkMode);
    void accentColorChanged();

private:
    void onFileChanged(const QString &path);
    void updateIconThemeHint();

private:
    QHash<QPlatformTheme::ThemeHint, QVariant> m_hints;
    QSettings *m_settings;
    QString m_settingsFile;
    QFileSystemWatcher *m_fileWatcher;
    QVariantMap m_values;
    qint64 m_paletteGeneration = 0;

    QString m_iconTheme;
};

#endif // HINTSSETTINGS_H
