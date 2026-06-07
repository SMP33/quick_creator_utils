#include "quick_creator_utilsconstants.h"
#include "quick_creator_utilstr.h"

#include <coreplugin/actionmanager/actioncontainer.h>
#include <coreplugin/actionmanager/actionmanager.h>
#include <coreplugin/actionmanager/command.h>
#include <coreplugin/coreconstants.h>
#include <coreplugin/editormanager/editormanager.h>
#include <coreplugin/editormanager/ieditor.h>
#include <coreplugin/icontext.h>
#include <coreplugin/icore.h>
#include <coreplugin/session.h>
#include <utils/treeviewcombobox.h>

#include <extensionsystem/iplugin.h>
#include <extensionsystem/pluginmanager.h>

#include <QAction>
#include <QApplication>
#include <QMainWindow>
#include <QMenu>
#include <QMessageBox>
#include <QMouseEvent>
#include <QScopeGuard>
#include <QSplitter>
#include <QTimer>

using namespace Core;

namespace Quick_creator_utils::Internal {

QObject *findByClassName(const QObject *const o, QLatin1String name)
{
    QObject *res = nullptr;
    for (auto *c : o->children()) {
        qDebug() << c->metaObject()->className();
        if (QLatin1String{c->metaObject()->className()} == name)
            res = c;
        else
            res = findByClassName(c, name);

        if (res)
            break;
    }
    return res;
}

class Quick_creator_utilsPlugin final : public ExtensionSystem::IPlugin
{
    Q_OBJECT
    Q_PLUGIN_METADATA(IID "org.qt-project.Qt.QtCreatorPlugin" FILE "Quick_creator_utils.json")

public:
    static constexpr int COLLAPSED_WIDTH{40};
    static constexpr int EXPANDED_WIDTH{static_cast<int>(2.5 * COLLAPSED_WIDTH)};

public:
    Quick_creator_utilsPlugin() = default;

    ~Quick_creator_utilsPlugin() final
    {
        // Unregister objects from the plugin manager's object pool
        // Other cleanup, if needed.
    }

    void initialize() final
    {
        // Set up this plugin's factories, if needed.
        // Register objects in the plugin manager's object pool, if needed. (rare)
        // Load settings
        // Add actions to menus
        // Connect to other plugins' signals
        // In the initialize function, a plugin can be sure that the plugins it
        // depends on have passed their initialize() phase.

        // If you need access to command line arguments or to report errors, use the
        //    Utils::Result<> IPlugin::initialize(const QStringList &arguments)
        // overload.

        ActionContainer *menu = ActionManager::createMenu(Constants::MENU_ID);
        menu->menu()->setTitle(Tr::tr("Quick Creator Utils"));
        ActionManager::actionContainer(Core::Constants::M_TOOLS)->addMenu(menu);

        ActionBuilder(this, Constants::TOGGLE_LEFT_ACTION_ID)
            .addToContainer(Constants::MENU_ID)
            .setText(Tr::tr("Toggle left"))
            .setDefaultKeySequence(QStringLiteral("Ctrl+Alt+Shift+L"))
            .addOnTriggered(this, &Quick_creator_utilsPlugin::toggleLeftPanel);

        ActionBuilder(this, Constants::TOGGLE_RIGHT_ACTION_ID)
            .addToContainer(Constants::MENU_ID)
            .setText(Tr::tr("Toggle right"))
            .setDefaultKeySequence(QStringLiteral("Ctrl+Alt+Shift+R"))
            .addOnTriggered(this, &Quick_creator_utilsPlugin::toggleRightPanel);

        ActionBuilder(this, Constants::SHOW_OUTLINE_ACTION_ID)
            .addToContainer(Constants::MENU_ID)
            .setText(Tr::tr("Show outline"))
            .setDefaultKeySequence(QStringLiteral("Ctrl+Alt+O"))
            .addOnTriggered(this, &Quick_creator_utilsPlugin::showOutlineActionTriggered);

        _enableAdjustAction = ActionBuilder(this, Constants::ENABLE_ADJUST_ACTION_ID)
                                  .addToContainer(Constants::MENU_ID)
                                  .setCheckable(true)
                                  .setChecked(true)
                                  .setText(Tr::tr("Enable editors width adjust"))
                                  .setDefaultKeySequence(QStringLiteral("Ctrl+Alt+A"))
                                  .addOnTriggered(this,
                                                  [this]() {
                                                      _isFirstTimeAdjust = true;
                                                      tryToAdjustEditors(EditorManager::instance()
                                                                             ->currentEditor());
                                                  })
                                  .commandAction();

        connect(SessionManager::instance(),
                &SessionManager::sessionLoaded,
                this,
                &Quick_creator_utilsPlugin::initializeBookmarks);

        _adjustConnections += connect(EditorManager::instance(),
                                      &EditorManager::currentEditorChanged,
                                      this,
                                      &Quick_creator_utilsPlugin::tryToAdjustEditors);

        _adjustConnections += connect(EditorManager::instance(),
                                      &EditorManager::editorOpened,
                                      this,
                                      &Quick_creator_utilsPlugin::tryToAdjustEditors);

        connect(EditorManager::instance(),
                &EditorManager::currentEditorChanged,
                this,
                &Quick_creator_utilsPlugin::adjustEditorToolbar);

        connect(EditorManager::instance(),
                &EditorManager::editorOpened,
                this,
                &Quick_creator_utilsPlugin::adjustEditorToolbar);

        connect(EditorManager::instance(), &EditorManager::documentOpened, this, [this]() {
            adjustEditorToolbar(EditorManager::currentEditor());
        });
    }

    void initializeBookmarks()
    {
        auto *pluginManager = ExtensionSystem::PluginManager::instance();
        auto *spec = pluginManager->specById("texteditor");
        auto *plugin = spec->plugin();

        auto *manager = findByClassName(plugin,
                                        QLatin1String{"TextEditor::Internal::BookmarkManager"});

        auto *model = static_cast<QAbstractItemModel *>(manager);

        QSet<QString> paths;
        QList<IEditor *> editors;
        for (int row = 0; row < model->rowCount(); ++row) {
            const auto index = model->index(row, 0);
            const auto path = model->data(index, Qt::UserRole + 2).toString() + "/"
                              + model->data(index, Qt::UserRole).toString();

            if (paths.contains(path))
                continue;
            paths.insert(path);

            auto editor = EditorManager::openEditor(
                Utils::FilePath::fromString(path),
                {},
                EditorManager::OpenEditorFlags{
                    EditorManager::OpenEditorFlag::DoNotChangeCurrentEditor
                    | EditorManager::OpenEditorFlag::IgnoreNavigationHistory
                    | EditorManager::OpenEditorFlag::DoNotMakeVisible
                    | EditorManager::OpenEditorFlag::DoNotChangeCurrentEditor
                    | EditorManager::OpenEditorFlag::DoNotRaise});

            if (editor) {
                editors.append(editor);
            }
        }
        EditorManager::closeEditors(editors);
    }

    void extensionsInitialized() final
    {
        // Retrieve objects from the plugin manager's object pool, if needed. (rare)
        // In the extensionsInitialized function, a plugin can be sure that all
        // plugins that depend on it have passed their initialize() and
        // extensionsInitialized() phase.
    }

    ShutdownFlag aboutToShutdown() final
    {
        // Save settings
        // Disconnect from signals that are not needed during shutdown
        // Hide UI (if you add UI that is not in the main window directly)
        return SynchronousShutdown;
    }

private:
    void showOutlineActionTriggered()
    {
        const auto manager = EditorManager::instance();
        if (auto *editor = manager->currentEditor(); nullptr != editor) {
            auto *toolbar = editor->toolBar();
            const auto candidates = toolbar->findChildren<QComboBox *>();

            if (!candidates.empty()) {
                auto *candidate = candidates.back();
                auto rect = candidate->window()->geometry();
                auto center = rect.center();
                rect.setHeight(rect.height() - 100);

                auto *view = candidate->view();

                view->setMaximumWidth(rect.width() / 2);
                view->setMinimumWidth(
                    qMin(std::max(
                             {view->sizeHintForColumn(0), view->minimumSizeHint().width(), 400}),
                         rect.width() / 2));

                rect.setWidth(view->width());

                candidate->QComboBox::showPopup();
                rect.moveCenter(center);
                view->window()->setGeometry(rect);
            }
        }
    }

    void tryToAdjustEditors(Core::IEditor *editor)
    {
        if (!_enableAdjustAction || !_enableAdjustAction->isChecked()) {
            _splitter = nullptr;
            return;
        }

        if (nullptr == editor)
            return;

        auto *widget = editor->widget();
        if (nullptr == widget)
            return;

        auto *container = widget->parentWidget();
        while (container) {
            if (auto *splitter = qobject_cast<QSplitter *>(container)) {
                adjustWidth(splitter);
                break;
            }

            container = container->parentWidget();
        }
    }

    void adjustWidth(QSplitter *splitter)
    {
        const auto guard = qScopeGuard([this]() { isAdjustQueued = false; });

        if (2 != splitter->count())
            return;

        if (!_enableAdjustAction || !_enableAdjustAction->isChecked()) {
            _splitter = nullptr;
            return;
        }

        _splitter = splitter;

        if (_isFirstTimeAdjust) {
            _isFirstTimeAdjust = false;
            for (auto &connection : _adjustConnections) {
                disconnect(connection);
            }
            _adjustConnections.clear();

            splitter->setOpaqueResize(true);

            _adjustConnections
                += connect(splitter, &QSplitter::splitterMoved, this, [this, splitter]() {
                       if (isAdjustQueued)
                           return;

                       isAdjustQueued = true;
                       QTimer::singleShot(0, this, [this, splitter]() {
                           QCoreApplication::sendEvent(splitter->focusWidget(),
                                                       new QMouseEvent(QEvent::MouseButtonRelease,
                                                                       QCursor::pos(),
                                                                       Qt::LeftButton,
                                                                       Qt::LeftButton,
                                                                       Qt::NoModifier));
                           adjustWidth(splitter);
                       });
                   });
        }

        const auto width = (splitter->width() - splitter->handleWidth()) / 2;
        splitter->setSizes({width, width});
    }

    void adjustEditorToolbar(Core::IEditor *editor)
    {
        // if (!editor)
        //     return;

        // auto *toolbarWidget = editor->toolBar()->parentWidget();
        // if (!toolbarWidget)
        //     return;

        // const auto combos = toolbarWidget->findChildren<QComboBox *>();
        // if (combos.empty())
        //     return;

        // qDebug() << combos;
        // auto *combo = combos.front();
    }

    void toggleLeftPanel()
    {
        if (!_splitter || 2 != _splitter->count())
            return;

        const auto sizes = _splitter->sizes();
        const auto l = sizes.at(0);
        const auto r = sizes.at(1);

        if (l >= EXPANDED_WIDTH) {
            _splitter->setSizes({COLLAPSED_WIDTH, l + r - COLLAPSED_WIDTH});
        } else {
            adjustWidth(_splitter);
        }
    }
    void toggleRightPanel()
    {
        if (!_splitter || 2 != _splitter->count())
            return;

        const auto sizes = _splitter->sizes();
        const auto l = sizes.at(0);
        const auto r = sizes.at(1);

        if (r >= EXPANDED_WIDTH) {
            _splitter->setSizes({l + r - COLLAPSED_WIDTH, COLLAPSED_WIDTH});
        } else {
            adjustWidth(_splitter);
        }
    }

private:
    QList<QMetaObject::Connection> _adjustConnections;

    bool _isFirstTimeAdjust{true};
    bool isAdjustQueued{false};
    QAction *_enableAdjustAction{nullptr};
    QSplitter *_splitter{nullptr};
};

} // namespace Quick_creator_utils::Internal

#include <quick_creator_utils.moc>
