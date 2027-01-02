/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2025 MuseScore Limited and others
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License version 3 as
 * published by the Free Software Foundation.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <https://www.gnu.org/licenses/>.
 */

#include "settings.h"

#include <QCoreApplication>
#include <QDateTime>
#include <QSettings>
#include <QStandardPaths>
#include <QDir>

#ifdef MUSE_MODULE_MULTIWINDOWS
#include "multiwindows/resourcelockguard.h"
#endif

#include "muse_app_config.h"
#include "muse_framework_config.h"

#include "containers.h"
#include "log.h"

using namespace muse;
using namespace muse::async;

static const std::string SETTINGS_RESOURCE_NAME("SETTINGS");

Settings* Settings::instance()
{
    static Settings s;
    return &s;
}

Settings::Settings()
{
#ifdef WIN_PORTABLE
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, dataPath().toQString());
    QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, dataPath().toQString());
#endif

#ifndef Q_OS_MAC
    QSettings::setDefaultFormat(QSettings::IniFormat);
#endif
}

Settings::~Settings()
{
    delete m_settings;
}

QSettings* Settings::qsettings() const
{
    if (!m_settings) {
        m_settings = new QSettings();
    }
    return m_settings;
}

io::path_t Settings::filePath() const
{
    return qsettings()->fileName();
}

const Settings::Items& Settings::items() const
{
    return m_isTransactionStarted ? m_localSettings : m_items;
}

/**
 * @brief Settings::reload method needed only for compatibility with the old MU preferences
 */
void Settings::reload()
{
    Items items = readItems();

    for (auto it = items.cbegin(); it != items.cend(); ++it) {
        setSharedValue(it->first, it->second.value);
    }
}

void Settings::setDataPath(const io::path_t& path)
{
    //! NOTE Otherwise the settings were already read from (and maybe written to) the previous path
    IF_ASSERT_FAILED(!m_settings) {
        delete m_settings;
        m_settings = nullptr;
    }

    m_dataPath = path;

    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dataPath.toQString());
    QSettings::setPath(QSettings::IniFormat, QSettings::SystemScope, m_dataPath.toQString());
    QSettings::setDefaultFormat(QSettings::IniFormat);
}

void Settings::load()
{
    m_items = readItems();
}

void Settings::reset(bool keepDefaultSettings, bool notifyAboutChanges, bool notifyOtherInstances)
{
    std::map<Key, Val> stickyValues;
    for (const auto& [key, item] : items()) {
        if (item.sticky && !(item.value == item.defaultValue)) {
            stickyValues[key] = item.value;
        }
    }

    qsettings()->clear();

    m_isTransactionStarted = false;

    std::vector<Settings::Key> locallyAddedKeys;
    for (auto it = m_localSettings.begin(); it != m_localSettings.end(); ++it) {
        auto item = m_items.find(it->first);
        if (item == m_items.end()) {
            locallyAddedKeys.push_back(it->first);
        } else {
            // UI currently has the values from m_localSettings but we've turned off the transaction.
            item->second.value = it->second.value;
        }
    }

    m_localSettings.clear();

    if (!keepDefaultSettings) {
        QDir(dataPath().toQString()).removeRecursively();
        QDir().mkpath(dataPath().toQString());
    }

    for (const auto& [key, value] : stickyValues) {
        writeValue(key, value);
    }

    if (!notifyAboutChanges) {
        return;
    }

    for (auto it = m_items.begin(); it != m_items.end(); ++it) {
        const Val value = muse::value(stickyValues, it->first, it->second.defaultValue);
        if (it->second.value == value) {
            continue;
        }

        it->second.value = value;

        Channel<Val>& channel = findChannel(it->first);
        channel.send(it->second.value);
    }

    for (auto it = locallyAddedKeys.cbegin(); it != locallyAddedKeys.cend(); ++it) {
        Channel<Val>& channel = findChannel(*it);
        channel.send(Val());
    }

    UNUSED(notifyOtherInstances);
#ifdef MUSE_MODULE_MULTIWINDOWS
    if (notifyOtherInstances && multiwindowsProvider()) {
        multiwindowsProvider()->settingsReset();
    }
#endif
}

static Val compat_QVariantToVal(const QVariant& var)
{
    if (!var.isValid()) {
        return Val();
    }

    switch (var.typeId()) {
    case QMetaType::QByteArray: return Val(var.toByteArray().toStdString());
    case QMetaType::QDateTime: return Val(var.toDateTime().toString(Qt::ISODate));
    case QMetaType::QStringList: {
        QStringList sl = var.toStringList();
        ValList vl;
        for (const QString& s : sl) {
            vl.push_back(Val(s));
        }
        return Val(vl);
    }
    default:
        break;
    }

    return Val::fromQVariant(var);
}

Settings::Items Settings::readItems() const
{
    Items result;
#ifdef MUSE_MODULE_MULTIWINDOWS
    muse::mi::ReadResourceLockGuard resource_lock(multiwindowsProvider.get(), SETTINGS_RESOURCE_NAME);
#endif
    for (const QString& key : qsettings()->allKeys()) {
        Item item;
        item.key = Key(std::string(), key.toStdString());
        item.value = compat_QVariantToVal(qsettings()->value(key));

        result[item.key] = item;
    }

    return result;
}

const Val& Settings::value(const Key& key) const
{
    return findItem(key).value;
}

const Val& Settings::defaultValue(const Key& key) const
{
    return findItem(key).defaultValue;
}

void Settings::setSharedValue(const Key& key, const Val& value)
{
    setLocalValue(key, value);
#ifdef MUSE_MODULE_MULTIWINDOWS
    if (multiwindowsProvider()) {
        multiwindowsProvider()->settingsSetValue(key.key, value);
    }
#endif
}

void Settings::setLocalValue(const Key& key, const Val& value)
{
    Item& item = findItem(key);

    if (!item.isNull() && item.value == value) {
        return;
    }

    if (!m_isTransactionStarted) {
        writeValue(key, value);
    }

    if (item.isNull()) {
        insertNewItem(key, value);
    } else {
        item.value = value;
    }

    auto it = m_channels.find(key);
    if (it != m_channels.end()) {
        async::Channel<Val> channel = it->second;
        channel.send(value);
    }
}

void Settings::writeValue(const Key& key, const Val& value)
{
#ifdef MUSE_MODULE_MULTIWINDOWS
    muse::mi::WriteResourceLockGuard resource_lock(multiwindowsProvider.get(), SETTINGS_RESOURCE_NAME);
#endif
    // TODO: implement writing/reading first part of key (module name)
    qsettings()->setValue(QString::fromStdString(key.key), value.toQVariant());
}

io::path_t Settings::dataPath() const
{
    if (!m_dataPath.empty()) {
        return m_dataPath;
    }

#ifdef WIN_PORTABLE
    return io::path_t(QDir::cleanPath(QString("%1/../../../Data/settings").arg(QCoreApplication::applicationDirPath())));
#else
    return io::path_t(QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
#endif
}

void Settings::setDefaultValue(const Key& key, const Val& value)
{
    Item& item = findItem(key);

    if (item.isNull()) {
        m_items[key] = Item{ key, value, value, "", false, Val(), Val() };
    } else {
        item.defaultValue = value;
        item.value.setType(value.type());
    }
}

void Settings::setDescription(const Key& key, const std::string& value)
{
    Item& item = findItem(key);
    if (item.isNull()) {
        return;
    }

    item.description = value;
}

void Settings::setCanBeManuallyEdited(const Settings::Key& key, bool canBeManuallyEdited, const Val& minValue, const Val& maxValue)
{
    Item& item = findItem(key);

    if (item.isNull()) {
        m_items[key] = Item{ key, Val(), Val(), "", canBeManuallyEdited, minValue, maxValue };
    } else {
        item.canBeManuallyEdited = canBeManuallyEdited;
        item.minValue = minValue;
        item.maxValue = maxValue;
    }
}

void Settings::setSticky(const Key& key)
{
    Item& item = findItem(key);
    IF_ASSERT_FAILED(!item.isNull()) {
        return;
    }

    item.sticky = true;
}

bool Settings::isSticky(const Key& key) const
{
    return findItem(key).sticky;
}

void Settings::insertNewItem(const Settings::Key& key, const Val& value)
{
    Item item = Item{ key, value, value, "", false, Val(), Val() };
    if (m_isTransactionStarted) {
        m_localSettings[key] = item;
    } else {
        m_items[key] = item;
    }
}

void Settings::beginTransaction(bool notifyToOtherInstances)
{
    if (m_isTransactionStarted) {
        LOGW() << "Transaction is already started";
        return;
    }

    m_localSettings = m_items;
    m_isTransactionStarted = true;

    UNUSED(notifyToOtherInstances)
#ifdef MUSE_MODULE_MULTIWINDOWS
    if (notifyToOtherInstances && multiwindowsProvider()) {
        multiwindowsProvider()->settingsBeginTransaction();
    }
#endif
}

void Settings::commitTransaction(bool notifyToOtherInstances)
{
    m_isTransactionStarted = false;

    for (auto it = m_localSettings.begin(); it != m_localSettings.end(); ++it) {
        Item& item = findItem(it->first);
        if (item.value == it->second.value) {
            continue;
        }

        if (item.isNull()) {
            insertNewItem(it->first, it->second.value);
        } else {
            item.value = it->second.value;
        }

        writeValue(it->first, it->second.value);
    }

    m_localSettings.clear();

    UNUSED(notifyToOtherInstances)
#ifdef MUSE_MODULE_MULTIWINDOWS
    if (notifyToOtherInstances && multiwindowsProvider()) {
        multiwindowsProvider()->settingsCommitTransaction();
    }
#endif
}

void Settings::rollbackTransaction(bool notifyToOtherInstances)
{
    m_isTransactionStarted = false;

    for (auto it = m_localSettings.begin(); it != m_localSettings.end(); ++it) {
        Item item = findItem(it->first);
        if (item.value == it->second.value) {
            continue;
        }

        Channel<Val>& channel = findChannel(it->first);
        channel.send(item.value);
    }

    m_localSettings.clear();

    UNUSED(notifyToOtherInstances)
#ifdef MUSE_MODULE_MULTIWINDOWS
    if (notifyToOtherInstances && multiwindowsProvider()) {
        multiwindowsProvider()->settingsRollbackTransaction();
    }
#endif
}

Settings::Item& Settings::findItem(const Key& key) const
{
    Items& items = m_isTransactionStarted ? m_localSettings : m_items;

    auto it = items.find(key);

    if (it == items.end()) {
        static Item null;
        return null;
    }

    return it->second;
}

async::Channel<Val>& Settings::findChannel(const Settings::Key& key) const
{
    auto it = m_channels.find(key);

    if (it == m_channels.end()) {
        static async::Channel<Val> null;
        return null;
    }

    return it->second;
}

async::Channel<Val> Settings::valueChanged(const Key& key) const
{
    return m_channels[key];
}

Settings::Key::Key(std::string moduleName, std::string key)
    : moduleName(std::move(moduleName)), key(std::move(key))
{
}

bool Settings::Key::operator==(const Key& k) const
{
    return key == k.key;
}

bool Settings::Key::operator<(const Key& k) const
{
    return key < k.key;
}

bool Settings::Key::isNull() const
{
    return key.empty();
}
