/*
 * SPDX-License-Identifier: GPL-3.0-only
 * MuseScore-CLA-applies
 *
 * MuseScore Studio
 * Music Composition & Notation
 *
 * Copyright (C) 2021 MuseScore Limited and others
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
#include "abstractmenumodel.h"

#include "rcommand/commandtypes.h"
#include "types/translatablestring.h"

#include "log.h"

using namespace muse::uicomponents;
using namespace muse::ui;
#ifdef MUSE_MODULE_ACTIONS_SUPPORT
using namespace muse::actions;
#endif

const int AbstractMenuModel::INVALID_ITEM_INDEX = -1;

AbstractMenuModel::AbstractMenuModel(QObject* parent)
    : QAbstractListModel(parent), muse::Contextable(muse::iocCtxForQmlObject(this))
{
}

QVariant AbstractMenuModel::data(const QModelIndex& index, int role) const
{
    int row = index.row();

    if (!isIndexValid(row)) {
        return QVariant();
    }

    MenuItem* item = m_items.at(row);

    switch (role) {
    case ItemRole: return QVariant::fromValue(item);
    case UserRole: return QVariant();
    }

    return QVariant();
}

bool AbstractMenuModel::isIndexValid(int index) const
{
    return index >= 0 && index < m_items.size();
}

int AbstractMenuModel::rowCount(const QModelIndex&) const
{
    return m_items.count();
}

QHash<int, QByteArray> AbstractMenuModel::roleNames() const
{
    static const QHash<int, QByteArray> roles {
        { ItemRole, "item" }
    };

    return roles;
}

void AbstractMenuModel::handleMenuItem(const QString& itemId)
{
    MenuItem& menuItem = findItem(itemId);

    std::string intent = menuItem.intent();
    if (muse::strings::startsWith(intent, "command://")) {
        auto params = menuItem.params();
        if (params.empty()) {
            dispatchCommand(rcommand::CommandQuery(intent));
        } else {
            dispatchCommand(rcommand::Command(intent), params);
        }
    } else {
#ifdef MUSE_MODULE_ACTIONS_SUPPORT
        UriQuery query(intent);
        if (query.isValid()) {
            dispatchAction(query);
        } else {
            dispatchAction(actions::ActionCode(intent), menuItem.args());
        }
#else
        UNREACHABLE;
#endif
    }
}

#ifdef MUSE_MODULE_ACTIONS_SUPPORT
void AbstractMenuModel::dispatchAction(const muse::actions::ActionCode& code, const muse::actions::ActionData& args)
{
    IF_ASSERT_FAILED(!muse::strings::startsWith(code, "command://")) {
        dispatchCommand(rcommand::Command(code));
        return;
    }
    dispatcher()->dispatch(code, args);
}

void AbstractMenuModel::dispatchAction(const muse::UriQuery& query)
{
    IF_ASSERT_FAILED(!muse::strings::startsWith(query.uri().scheme(), "command")) {
        dispatchCommand(rcommand::CommandQuery(query));
        return;
    }
    dispatcher()->dispatch(query);
}

#endif

void AbstractMenuModel::dispatchCommand(const muse::rcommand::Command& command, const muse::rcommand::Params& params)
{
    commandDispatcher()->dispatch(command, params, muse::rcommand::RequestType::UI);
}

void AbstractMenuModel::dispatchCommand(const muse::rcommand::CommandQuery& query)
{
    commandDispatcher()->dispatch(query, muse::rcommand::RequestType::UI);
}

QVariantMap AbstractMenuModel::get(int index)
{
    QVariantMap result;

    QHash<int, QByteArray> names = roleNames();
    QHashIterator<int, QByteArray> i(names);
    while (i.hasNext()) {
        i.next();
        QModelIndex idx = this->index(index, 0);
        QVariant data = idx.data(i.key());
        result[i.value()] = data;
    }

    return result;
}

void AbstractMenuModel::load()
{
    subscribeOnChanges();
}

QVariantList AbstractMenuModel::itemsProperty() const
{
    QVariantList items;

    for (MenuItem* item: m_items) {
        items << QVariant::fromValue(item);
    }

    return items;
}

const MenuItemList& AbstractMenuModel::items() const
{
    return m_items;
}

void AbstractMenuModel::setItems(const MenuItemList& items)
{
    TRACEFUNC;

    beginResetModel();
    m_items = items;
    updateShortcutsAll();
    endResetModel();

    emit itemsChanged();
}

void AbstractMenuModel::clear()
{
    setItems(MenuItemList());
}

int AbstractMenuModel::itemIndex(const QString& itemId) const
{
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items[i]->id() == itemId) {
            return i;
        }
    }

    return INVALID_ITEM_INDEX;
}

MenuItem& AbstractMenuModel::item(int index)
{
    MenuItem& item = *m_items[index];
    if (item.isValid()) {
        return item;
    }

    static MenuItem dummy;
    return dummy;
}

MenuItem& AbstractMenuModel::findItem(const QString& itemId)
{
    return item(m_items, itemId);
}

#ifdef MUSE_MODULE_ACTIONS_SUPPORT
MenuItem& AbstractMenuModel::findItem(const ActionCode& actionCode)
{
    MenuItemList list = items(m_items, actionCode);
    if (list.empty()) {
        static MenuItem dummy;
        return dummy;
    }

    if (list.size() > 1) {
        LOGD() << "There is more than one item for " << actionCode << ", will return the first one found";
    }

    return *list.front();
}

MenuItemList AbstractMenuModel::findItems(const ActionCode& actionCode)
{
    return items(m_items, actionCode);
}

#endif

MenuItem& AbstractMenuModel::findItem(const muse::rcommand::Command& command)
{
    MenuItemList list = items(m_items, command);
    if (list.empty()) {
        static MenuItem dummy;
        return dummy;
    }

    if (list.size() > 1) {
        LOGD() << "There is more than one item for " << command << ", will return the first one found";
    }

    return *list.front();
}

MenuItemList AbstractMenuModel::findItems(const muse::rcommand::Command& command)
{
    return items(m_items, command);
}

MenuItem& AbstractMenuModel::findMenu(const QString& menuId)
{
    return menu(m_items, menuId);
}

MenuItem* AbstractMenuModel::makeMenu(const TranslatableString& title, const MenuItemList& items,
                                      const QString& menuId, bool enabled)
{
    MenuItem* item = new MenuItem(this);
    item->setId(menuId);
    item->setTitle(title);
    item->setSubitems(items);
    item->setEnabled(enabled);

    updateShortcuts(item);

    return item;
}

MenuItem* AbstractMenuModel::makeMenuItem(const muse::rcommand::Command& command,
                                          const muse::rcommand::Params& params,
                                          const TranslatableString& title)
{
    const rcommand::CommandInfo& info = commandsRegister()->commandInfo(command);
    if (!info.isValid()) {
        LOGW() << "not found command: " << command.toString();
        return nullptr;
    }

    MenuItem* item = new MenuItem(info, this);
    item->setCommand(command);
    item->setParams(params);
    item->setCommandState(commandsState()->commandState(command));

    if (!title.isEmpty()) {
        item->setTitle(title);
    }

    return item;
}

MenuItem* AbstractMenuModel::makeMenuItem(const rcommand::Command& command, const TranslatableString& title)
{
    return makeMenuItem(command, {}, title);
}

MenuItem* AbstractMenuModel::makeMenuItem(const rcommand::CommandQuery& query, const TranslatableString& title)
{
    return makeMenuItem(rcommand::Command(query.uri()), query.params(), title);
}

#ifdef MUSE_MODULE_ACTIONS_SUPPORT
MenuItem* AbstractMenuModel::makeMenuItem(const ActionCode& actionCode, const TranslatableString& title)
{
    if (muse::strings::startsWith(actionCode, "command://")) {
        return makeMenuItem(rcommand::CommandQuery(actionCode), title);
    }

    const UiAction& action = uiActionsRegister()->action(actionCode);
    if (!action.isValid()) {
        LOGW() << "not found action: " << actionCode;
        return nullptr;
    }

    MenuItem* item = new MenuItem(action, this);
    item->setState(uiActionsRegister()->actionState(actionCode));

    if (!title.isEmpty()) {
        item->setTitle(title);
    }

    ActionQuery q(actionCode);
    if (q.isValid()) {
        item->setQuery(q);
    }

    return item;
}

#endif

MenuItem* AbstractMenuModel::makeSeparator()
{
    MenuItem* item = new MenuItem(this);
    item->setTitle({});
    return item;
}

MenuItemList AbstractMenuModel::makeItems(const MenuCommandList& commands)
{
    MenuItemList list;
    for (const auto& command : commands) {
        if (MenuItem* item = makeMenuItem(command)) {
            list.append(item);
        }
    }
    return list;
}

MenuItemList AbstractMenuModel::makeItems(const MenuCommandGroups& commandGroups)
{
    MenuItemList list;
    for (auto it = commandGroups.begin(); it != commandGroups.end(); it++) {
        list.append(makeItems(*it));
        if (std::next(it) != commandGroups.end()) {
            list.append(makeSeparator());
        }
    }
    return list;
}

void AbstractMenuModel::subscribeOnChanges()
{
    if (m_subscribedOnChanges) {
        return;
    }

    commandsState()->commandStateChanged().onReceive(this, [this](const rcommand::Command& command, const rcommand::CommandState& state) {
        onCommandStateChanged(command, state);
    });

#ifdef MUSE_MODULE_ACTIONS_SUPPORT
    uiActionsRegister()->actionStateChanged().onReceive(this, [this](const ActionCodeList& codes) {
        onActionsStateChanges(codes);
    });
#endif

    commandShortcutsRegister()->shortcutsChanged().onNotify(this, [this]() {
        updateShortcutsAll();
    });

    m_subscribedOnChanges = true;
}

void AbstractMenuModel::onCommandStateChanged(const rcommand::Command& command, const rcommand::CommandState& state)
{
    updateState(m_items, command, state);
}

#ifdef MUSE_MODULE_ACTIONS_SUPPORT
void AbstractMenuModel::onActionsStateChanges(const muse::actions::ActionCodeList& codes)
{
    TRACEFUNC;

    if (codes.empty()) {
        return;
    }

    std::map<actions::ActionCode, ui::UiActionState> states;
    updateState(m_items, codes, states);
}

#endif

void AbstractMenuModel::setItem(int index, MenuItem* item)
{
    if (!isIndexValid(index)) {
        return;
    }

    m_items[index] = item;

    QModelIndex modelIndex = this->index(index);
    emit dataChanged(modelIndex, modelIndex);
}

MenuItem& AbstractMenuModel::item(MenuItemList& items, const QString& itemId)
{
    for (MenuItem* menuItem : items) {
        if (!menuItem) {
            continue;
        }
        if (menuItem->id() == itemId) {
            return *menuItem;
        }

        auto subitems = menuItem->subitems();
        if (!subitems.empty()) {
            MenuItem& subitem = item(subitems, itemId);
            if (subitem.id() == itemId) {
                return subitem;
            }
        }
    }

    static MenuItem dummy;
    return dummy;
}

#ifdef MUSE_MODULE_ACTIONS_SUPPORT
MenuItemList AbstractMenuModel::items(const MenuItemList& items, const ActionCode& actionCode) const
{
    MenuItemList result;

    for (MenuItem* menuItem : items) {
        if (!menuItem) {
            continue;
        }

        if (menuItem->actionCode() == actionCode) {
            result.append(menuItem);
        }

        auto subitems = menuItem->subitems();
        if (!subitems.empty()) {
            MenuItemList list = this->items(subitems, actionCode);
            if (!list.empty()) {
                result.append(list);
            }
        }
    }

    return result;
}

#endif

MenuItemList AbstractMenuModel::items(const MenuItemList& items, const muse::rcommand::Command& command) const
{
    MenuItemList result;

    for (MenuItem* menuItem : items) {
        if (!menuItem) {
            continue;
        }

        if (menuItem->command() == command) {
            result.append(menuItem);
        }

        auto subitems = menuItem->subitems();
        if (!subitems.empty()) {
            MenuItemList list = this->items(subitems, command);
            if (!list.empty()) {
                result.append(list);
            }
        }
    }

    return result;
}

MenuItem& AbstractMenuModel::menu(MenuItemList& items, const QString& menuId)
{
    for (MenuItem* item : items) {
        if (!item) {
            continue;
        }

        if (item->id() == menuId) {
            return *item;
        }

        auto subitems = item->subitems();
        MenuItem& menuItem = menu(subitems, menuId);
        if (menuItem.isValid()) {
            return menuItem;
        }
    }

    static MenuItem dummy;
    return dummy;
}

void AbstractMenuModel::updateState(MenuItemList& items, const rcommand::Command& command, const rcommand::CommandState& state)
{
    for (MenuItem* menuItem : items) {
        if (!menuItem) {
            continue;
        }

        if (command == menuItem->command()) {
            menuItem->setCommandState(state);
        }

        MenuItemList subitems = menuItem->subitems();
        if (!subitems.empty()) {
            updateState(subitems, command, state);
        }
    }
}

#ifdef MUSE_MODULE_ACTIONS_SUPPORT
void AbstractMenuModel::updateState(MenuItemList& items, const actions::ActionCodeList& codes,
                                    std::map<actions::ActionCode, ui::UiActionState>& states)
{
    for (MenuItem* menuItem : items) {
        if (!menuItem) {
            continue;
        }

        ActionCode code = menuItem->actionCode();
        if (muse::contains(codes, code)) {
            if (!muse::contains(states, code)) {
                states.insert({ code, uiActionsRegister()->actionState(code) });
            }
            menuItem->setState(states.at(code));
        }

        MenuItemList subitems = menuItem->subitems();
        if (!subitems.empty()) {
            updateState(subitems, codes, states);
        }
    }
}

#endif

void AbstractMenuModel::updateShortcutsAll()
{
    for (MenuItem* menuItem : m_items) {
        if (!menuItem) {
            continue;
        }

        updateShortcuts(menuItem);
    }
}

void AbstractMenuModel::updateShortcuts(MenuItem* item)
{
    std::vector<std::string> shortcuts = commandShortcutsRegister()->shortcut(item->command()).sequences;
    item->setShortcuts(shortcuts);

    for (MenuItem* subItem : item->subitems()) {
        if (!subItem) {
            continue;
        }

        updateShortcuts(subItem);
    }
}
