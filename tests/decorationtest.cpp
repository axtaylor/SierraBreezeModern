#include "sbmgeometry.h"
#include "sbmexceptionlist.h"
#include "config-sbm.h"

#include <KCModule>
#include <KPluginFactory>
#include <QApplication>
#include <QCheckBox>
#include <QDir>
#include <QFileInfo>
#include <QSpinBox>
#include <QTemporaryDir>
#include <QTest>
#include <memory>

#ifdef DECORATION_PATH
#include <KDecoration3/Decoration>
#include <KDecoration3/DecorationButtonGroup>
#include <KDecoration3/DecorationSettings>
#include <QPainter>
#include <QPluginLoader>
#include <QQmlComponent>
#include <QQmlEngine>
#endif

class DecorationTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void projectIdentity()
    {
        const KPluginMetaData panel(QStringLiteral(KCM_PATH));
        QCOMPARE(panel.name(), QStringLiteral("SierraBreezeModern"));
        QCOMPARE(panel.pluginId(), QStringLiteral("kcm_sierrabreezemoderndecoration"));
        SierraBreezeModern::InternalSettings defaults;
        QCOMPARE(QFileInfo(defaults.config()->name()).fileName(), QStringLiteral("sierrabreezemodernrc"));
#ifdef DECORATION_PATH
        const KPluginMetaData decoration(QStringLiteral(DECORATION_PATH));
        QCOMPARE(decoration.name(), panel.name());
        QCOMPARE(decoration.pluginId(), QStringLiteral("sierrabreezemodern"));
        QCOMPARE(decoration.value(QStringLiteral("X-KDE-ConfigModule")), panel.pluginId());
        QCOMPARE(decoration.rawData().value("org.kde.kdecoration3").toObject().value("defaultTheme").toString(), panel.name());
#endif
    }

    void cornerSettings()
    {
        auto result = KPluginFactory::instantiatePlugin<KCModule>(KPluginMetaData(QStringLiteral(KCM_PATH)));
        QVERIFY2(result, qPrintable(result.errorString));
        std::unique_ptr<KCModule> module(result.plugin);
        module->load();
        auto top = module->widget()->findChild<QCheckBox *>("roundedTopCornersWhenMaximized");
        auto bottom = module->widget()->findChild<QCheckBox *>("roundedBottomCorners");
        auto radius = module->widget()->findChild<QSpinBox *>("cornerRadiusSpinBox");
        auto spacing = module->widget()->findChild<QCheckBox *>("fractionalTitleSpacing");
        auto mac = module->widget()->findChild<QCheckBox *>("macOsButtonLayout");
        QVERIFY(top && bottom && radius && spacing && mac);
        for (auto option : {spacing, mac}) {
            QVERIFY(!option->isChecked());
            option->click();
            QVERIFY(module->needsSave());
            module->save();
            module->load();
            QVERIFY(option->isChecked() && !module->needsSave());
            module->defaults();
            QVERIFY(!option->isChecked() && module->needsSave());
            module->save();
            module->load();
            QVERIFY(!option->isChecked() && !module->needsSave());
        }
        QVERIFY(!top->isChecked() && !bottom->isChecked());
        top->click();
        QVERIFY(module->needsSave());
        module->save();
        module->load();
        QVERIFY(top->isChecked() && !bottom->isChecked());
        QVERIFY(!module->needsSave());
        module->defaults();
        QVERIFY(!top->isChecked() && module->needsSave());
        module->load();
        QVERIFY(top->isChecked() && !module->needsSave());

        QCOMPARE(bottom->isHidden(), !SBM_HAVE_BORDER_RADIUS);
        bottom->click();
        radius->setValue(8);
        module->save();
        module->load();
        QVERIFY(top->isChecked() && bottom->isChecked());
        QCOMPARE(radius->value(), 8);
        module->defaults();
        QVERIFY(module->needsSave());
        QVERIFY(!top->isChecked() && !bottom->isChecked());
        module->save();
        module->load();
        QVERIFY(!top->isChecked() && !bottom->isChecked());
    }

#ifdef DECORATION_PATH
    void decorationPreview()
    {
        SierraBreezeModern::InternalSettings settings;
        settings.setTitleAlignment(SierraBreezeModern::InternalSettings::AlignLeft);
        settings.setCornerRadius(8);
        settings.setRoundedBottomCorners(true);
        QVERIFY(settings.save());

        QQmlEngine engine;
        QQmlComponent component(&engine);
        component.setData(R"(
            import QtQuick
            import org.kde.kwin.private.kdecoration as K
            K.Decoration {
                width: 600
                height: 300
                property K.Bridge factory: K.Bridge { plugin: "sierrabreezemodern" }
                bridge: factory.bridge
                settings: K.Settings { bridge: factory.bridge; borderSizesIndex: 0 }
            }
        )", QUrl());
        if (component.errorString().contains(QStringLiteral("is not installed")))
            QSKIP("KWin's decoration preview module is unavailable");
        QScopedPointer<QObject> preview(component.create());
        QVERIFY2(preview, qPrintable(component.errorString()));
        QVERIFY(QPluginLoader(QStringLiteral(DECORATION_PATH)).isLoaded());
        auto decoration = preview->property("decoration").value<KDecoration3::Decoration *>();
        auto client = preview->property("client").value<QObject *>();
        QVERIFY(decoration && client);
        QVERIFY(client->setProperty("caption", QStringLiteral("Left aligned window")));
        QVERIFY(client->setProperty("width", 480.8));
        QCoreApplication::processEvents();
        QCOMPARE(decoration->size().width(), 480.8);
        QVERIFY(decoration->borderTop() > 0);
        const auto render = [decoration]() {
            QImage image(decoration->size().toSize(), QImage::Format_ARGB32_Premultiplied);
            image.fill(Qt::transparent);
            QPainter painter(&image);
            decoration->paint(&painter, decoration->rect());
            return image;
        };
        const auto image = render();
        const int y = int(decoration->borderTop()) / 2;
        QVERIFY(image.pixelColor(image.width() - 1, y).alpha() > 0);
        QVERIFY(client->setProperty("caption", QString()));
        const auto blank = render();
        const QRect leftHalf(0, 0, image.width() / 2, int(decoration->borderTop()));
        QVERIFY(image.copy(leftHalf) != blank.copy(leftHalf));
        QCOMPARE(image.copy(leftHalf.translated(leftHalf.width(), 0)),
                 blank.copy(leftHalf.translated(leftHalf.width(), 0)));
        QVERIFY(client->setProperty("caption", QString(300, QChar('W'))));
        QVERIFY(client->setProperty("width", 90.5));
        QVERIFY(!render().isNull());
        QVERIFY(client->setProperty("width", 480.8));
#if SBM_HAVE_BORDER_RADIUS
        QVERIFY(decoration->borderRadius().bottomLeft() > 0);
        QVERIFY(client->setProperty("bordersLeftEdge", true));
        QCOMPARE(decoration->borderRadius().bottomLeft(), 0.);
        QVERIFY(decoration->borderRadius().bottomRight() > 0);
#endif
        QVERIFY(client->setProperty("maximizedHorizontally", true));
        QVERIFY(client->setProperty("maximizedVertically", true));
        QCOMPARE(decoration->titleBar().width(), decoration->size().width());
        QVERIFY(render().pixelColor(0, 0).alpha() > 0);
        settings.setRoundedTopCornersWhenMaximized(true);
        QVERIFY(settings.save());
        auto previewSettings = preview->property("settings").value<QObject *>();
        QVERIFY(previewSettings);
        auto decorationSettings = previewSettings->property("settings").value<QObject *>();
        QVERIFY(decorationSettings);
        QVERIFY(QMetaObject::invokeMethod(decorationSettings, "reconfigured"));
        QCOMPARE(render().pixelColor(0, 0).alpha(), 0);

        using Group = KDecoration3::DecorationButtonGroup;
        using Type = KDecoration3::DecorationButtonType;
        const auto layout = [decoration]() {
            QList<QList<Type>> groups;
            for (auto group : decoration->findChildren<Group *>()) {
                QList<Type> buttons;
                for (auto button : group->buttons())
                    buttons.append(button->type());
                groups.append(buttons);
            }
            return groups;
        };
        const auto original = layout();
        QCOMPARE(original.size(), 2);
        settings.setMacOsButtonLayout(true);
        QVERIFY(settings.save());
        QVERIFY(QMetaObject::invokeMethod(decorationSettings, "reconfigured"));
        QCoreApplication::processEvents();
        const QList<QList<Type>> expected{{Type::Close, Type::Minimize, Type::Maximize}, {}};
        QCOMPARE(layout(), expected);
        const auto left = decoration->findChildren<Group *>().first();
        QVERIFY(left->geometry().left() < decoration->size().width() / 2);
        const auto x = [left](int index) { return left->buttons().at(index)->geometry().left(); };
        QVERIFY(x(0) < x(1));
        // The window is still maximized here. Spacing must stay even at the screen edge.
        QCOMPARE(x(1) - x(0), x(2) - x(1));
        auto plasma = qobject_cast<KDecoration3::DecorationSettings *>(decorationSettings);
        QVERIFY(plasma);
        Q_EMIT plasma->decorationButtonsLeftChanged({Type::Menu});
        Q_EMIT plasma->decorationButtonsRightChanged({Type::Close});
        QCOMPARE(layout(), expected);
        settings.setMacOsButtonLayout(false);
        QVERIFY(settings.save());
        QVERIFY(QMetaObject::invokeMethod(decorationSettings, "reconfigured"));
        QCoreApplication::processEvents();
        QCOMPARE(layout(), original);
#if SBM_HAVE_BORDER_RADIUS
        QCOMPARE(decoration->borderRadius().bottomRight(), 0.);
#endif

        // Focus changes and unrelated reloads must reuse the rendered shadows.
        const auto reload = [&]() {
            return settings.save() && QMetaObject::invokeMethod(decorationSettings, "reconfigured");
        };
        const auto setActive = [client](bool active) {
            return client->setProperty("active", active) && client->property("active").toBool() == active;
        };
        QVERIFY(setActive(true));
        const auto shared = decoration->shadow();
        QVERIFY(shared);
        QVERIFY(setActive(false));
        QCOMPARE(decoration->shadow(), shared);
        QVERIFY(reload());
        QCOMPARE(decoration->shadow(), shared);

        settings.setSpecificShadowsInactiveWindows(true);
        settings.setShadowSizeInactiveWindows(SierraBreezeModern::InternalSettings::ShadowSmallInactiveWindows);
        QVERIFY(reload());
        const auto inactive = decoration->shadow();
        QVERIFY(inactive && inactive != shared);
        QVERIFY(setActive(true));
        QCOMPARE(decoration->shadow(), shared);
        QVERIFY(setActive(false));
        QCOMPARE(decoration->shadow(), inactive);

        // An inactive window keeps its own shadow when the active one changes.
        settings.setShadowStrength(100);
        QVERIFY(reload());
        QCOMPARE(decoration->shadow(), inactive);
        QVERIFY(setActive(true));
        QVERIFY(decoration->shadow() && decoration->shadow() != shared);
        const auto weaker = decoration->shadow();
        settings.setCornerRadius(12);
        QVERIFY(reload());
        QVERIFY(decoration->shadow() != weaker);
        settings.setShadowSize(SierraBreezeModern::InternalSettings::ShadowNone);
        QVERIFY(reload());
        QVERIFY(!decoration->shadow());
    }
#endif

    void topCornerGeometry()
    {
        const QRectF rect(2.5, 1, 100.5, 32);
        QVERIFY(SierraBreezeModern::CornerRadii().path({}).isEmpty());
        for (qreal radius : {0., 8., 100.}) {
            const auto path = SierraBreezeModern::CornerRadii{radius, radius, 0, 0}.path(rect);
            QCOMPARE(path.boundingRect(), rect);
            for (qreal x : {rect.left() + 0.5, rect.right() - 0.5}) {
                QCOMPARE(path.contains(QPointF(x, rect.top() + 0.5)), radius == 0);
                QVERIFY(path.contains(QPointF(x, rect.bottom() - 0.5)));
            }
        }
    }

    void frameGeometry()
    {
        const QRectF frame(0, 0, 800.8, 400);
        QCOMPARE(SierraBreezeModern::titleBarRect(frame, 32).right(), frame.right());
        const auto square = SierraBreezeModern::windowCorners(10, {}, false, false, false);
        QVERIFY(square.path(frame).contains(QPointF(0.5, 399.5)));
        QVERIFY(square.path(frame).contains(QPointF(800.3, 399.5)));

        const auto tiled = SierraBreezeModern::windowCorners(10, Qt::LeftEdge, false, false, true);
        const auto path = tiled.path(frame);
        QVERIFY(path.contains(QPointF(0.5, 0.5)));
        QVERIFY(path.contains(QPointF(0.5, 399.5)));
        QVERIFY(!path.contains(QPointF(800.3, 399.5)));
        QCOMPARE(tiled.bottomLeft, 0.);
        QCOMPARE(tiled.bottomRight, 10.);
        QCOMPARE(SierraBreezeModern::windowCorners(10, Qt::BottomEdge, false, false, true).bottomRight, 0.);
        QCOMPARE(SierraBreezeModern::windowCorners(10, Qt::RightEdge, false, false, true).bottomRight, 0.);

        const Qt::Edges all = Qt::LeftEdge | Qt::RightEdge | Qt::TopEdge | Qt::BottomEdge;
        QCOMPARE(SierraBreezeModern::windowCorners(10, all, true, false, true).topLeft, 0.);
        const auto maximized = SierraBreezeModern::windowCorners(10, all, true, true, true);
        QCOMPARE(maximized.topLeft, 10.);
        QCOMPARE(maximized.topRight, 10.);
        QCOMPARE(maximized.bottomLeft, 0.);
        QCOMPARE(maximized.bottomRight, 0.);
    }

    void titleFontSpacing()
    {
        QFont font(QStringLiteral("SF Pro Text"), 10);
        font.setHintingPreference(QFont::PreferFullHinting);
        QCOMPARE(SierraBreezeModern::titleFont(font, false), font);
        const auto adjusted = SierraBreezeModern::titleFont(font, true);
        QCOMPARE(adjusted.hintingPreference(), QFont::PreferVerticalHinting);
        QCOMPARE(adjusted.kerning(), font.kerning());
        QCOMPARE(adjusted.letterSpacing(), font.letterSpacing());
        QCOMPARE(font.hintingPreference(), QFont::PreferFullHinting);

        const auto fractionalWidths = [](const QFont &font) {
            const QFontMetricsF metrics(font);
            int count = 0;
            for (char letter = 'a'; letter <= 'z'; ++letter) {
                const qreal width = metrics.horizontalAdvance(QLatin1Char(letter));
                count += qAbs(width - qRound(width)) > 0.01;
            }
            return count;
        };
        QCOMPARE(fractionalWidths(font), 0);
        QVERIFY(fractionalWidths(adjusted) > 0);
    }

    void captionGeometry()
    {
        const QRectF area(20, 4, 760.8, 32);
        const QRectF right(700.5, 4, 60, 32);
        const auto leftAligned = SierraBreezeModern::captionBounds(area, {}, right, 6, 2);
        QCOMPARE(leftAligned.left(), 28.);
        QCOMPARE(leftAligned.right(), 694.5);
        const QRectF left(24.5, 4, 33, 32);
        QCOMPARE(SierraBreezeModern::captionBounds(area, left, {}, 6, 2).left(), 63.5);
        QVERIFY(SierraBreezeModern::captionBounds(QRectF(0, 0, 55, 30), left, {}, 6, 2).isEmpty());
    }

    void topCornerCost()
    {
        QPainterPath path;
        QBENCHMARK {
            path = SierraBreezeModern::CornerRadii{8, 8, 0, 0}.path(QRectF(0, 0, 1920, 36));
        }
        QVERIFY(!path.isEmpty());
    }

    void dialogOnlyRule()
    {
        SierraBreezeModern::InternalSettings rule;
        rule.setEnabled(true);
        rule.setExceptionPattern(QStringLiteral("^Example$"));
        rule.setIsDialog(true);
        const QString name = QStringLiteral("Example");
        QVERIFY(!SierraBreezeModern::ExceptionList::matches(rule, name, false));
        QVERIFY(SierraBreezeModern::ExceptionList::matches(rule, name, true));
        QVERIFY(!SierraBreezeModern::ExceptionList::matches(rule, QStringLiteral("Other"), true));
        rule.setIsDialog(false);
        QVERIFY(SierraBreezeModern::ExceptionList::matches(rule, name, false));
        rule.setExceptionPattern(QStringLiteral("["));
        QVERIFY(!SierraBreezeModern::ExceptionList::matches(rule, name, true));
        rule.setExceptionPattern(QString());
        QVERIFY(!SierraBreezeModern::ExceptionList::matches(rule, name, true));
        rule.setExceptionPattern(name);
        rule.setEnabled(false);
        QVERIFY(!SierraBreezeModern::ExceptionList::matches(rule, name, true));
    }

    void exceptionRoundTrip()
    {
        auto config = KSharedConfig::openConfig(QStringLiteral("exceptiontestrc"));
        auto rule = SierraBreezeModern::InternalSettingsPtr::create();
        rule->setExceptionPattern(QStringLiteral("Example"));
        rule->setIsDialog(true);
        rule->setSystemForegroundColor(true);
        SierraBreezeModern::ExceptionList({rule}).writeConfig(config);

        SierraBreezeModern::ExceptionList restored;
        restored.readConfig(config);
        QCOMPARE(restored.get().size(), 1);
        QCOMPARE(restored.get().first()->exceptionPattern(), rule->exceptionPattern());
        QVERIFY(restored.get().first()->isDialog());
        QVERIFY(restored.get().first()->systemForegroundColor());

        QCOMPARE(config->groupList().size(), 1);
        const auto group = config->groupList().first();
        config->group(group).deleteEntry("SystemForegroundColor");
        SierraBreezeModern::InternalSettings global;
        global.setSystemForegroundColor(true);
        QVERIFY(global.save());
        restored.readConfig(config);
        QVERIFY(restored.get().first()->systemForegroundColor());

        rule->setSystemForegroundColor(false);
        SierraBreezeModern::ExceptionList({rule}).writeConfig(config);
        restored.readConfig(config);
        QVERIFY(!restored.get().first()->systemForegroundColor());

        SierraBreezeModern::ExceptionList().writeConfig(config);
        restored.readConfig(config);
        QVERIFY(restored.get().isEmpty());
    }
};

int main(int argc, char **argv)
{
    QTemporaryDir config;
    if (!config.isValid())
        return 1;
    qputenv("XDG_CONFIG_HOME", config.path().toUtf8());
    qputenv("XDG_CONFIG_DIRS", config.filePath("system").toUtf8());
    qputenv("QT_QPA_PLATFORM", "offscreen");
    // Saving the KCM sends a reload signal to KWin on the session bus.
    qputenv("DBUS_SESSION_BUS_ADDRESS", "disabled:");
    QApplication app(argc, argv);
#ifdef DECORATION_PATH
    const QString directory = config.filePath("org.kde.kdecoration3");
    const QFileInfo plugin(QStringLiteral(DECORATION_PATH));
    if (!QDir().mkpath(directory) || !QFile::link(plugin.filePath(), directory + '/' + plugin.fileName()))
        return 1;
    QCoreApplication::addLibraryPath(config.path());
#endif
    DecorationTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "decorationtest.moc"
