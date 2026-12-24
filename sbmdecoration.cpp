/*
 * Copyright 2014  Martin Gräßlin <mgraesslin@kde.org>
 * Copyright 2014  Hugo Pereira Da Costa <hugo.pereira@free.fr>
 * Copyright 2018  Vlad Zahorodnii <vlad.zahorodnii@kde.org>
 *
 * This program is free software; you can redistribute it and/or
 * modify it under the terms of the GNU General Public License as
 * published by the Free Software Foundation; either version 2 of
 * the License or (at your option) version 3 or any later version
 * accepted by the membership of KDE e.V. (or its successor approved
 * by the membership of KDE e.V.), which shall act as a proxy
 * defined in Section 14 of version 3 of the license.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "sbmdecoration.h"

#include "sbm.h"
#include "sbmgeometry.h"
#include "sbmsettingsprovider.h"
#include "config-sbm.h"

#include "sbmbutton.h"
#include "sbmsizegrip.h"

#include "sbmboxshadowrenderer.h"

#include <KDecoration3/DecoratedWindow>
#include <KDecoration3/DecorationButtonGroup>
#include <KDecoration3/DecorationSettings>
#include <KDecoration3/DecorationShadow>

#include <KColorUtils>
#include <KPluginFactory>

#include <QPainter>
#include <QTextStream>
#include <QTimer>

#if SBM_HAVE_X11
#include <QtGui/private/qtx11extras_p.h>
#endif

#include <cmath>

K_PLUGIN_FACTORY_WITH_JSON(
    SierraBreezeModernDecoFactory,
    "sierrabreezemodern.json",
    registerPlugin<SierraBreezeModern::Decoration>();
    registerPlugin<SierraBreezeModern::Button>();
)

namespace
{
    struct ShadowParams
    {
        ShadowParams()
            : offset(QPoint(0, 0)), radius(0), opacity(0) {}

        ShadowParams(const QPoint &offset, int radius, qreal opacity)
            : offset(offset), radius(radius), opacity(opacity) {}

        QPoint offset;
        int radius;
        qreal opacity;
    };

    struct CompositeShadowParams
    {
        CompositeShadowParams() = default;

        CompositeShadowParams(
            const QPoint &offset,
            const ShadowParams &shadow1,
            const ShadowParams &shadow2)
            : offset(offset), shadow1(shadow1), shadow2(shadow2) {}

        bool isNone() const
        {
            return qMax(shadow1.radius, shadow2.radius) == 0;
        }

        QPoint offset;
        ShadowParams shadow1;
        ShadowParams shadow2;
    };

    const CompositeShadowParams s_shadowParams[] = {
        // None
        CompositeShadowParams(),
        // Small
        CompositeShadowParams(
            QPoint(0, 4),
            ShadowParams(QPoint(0, 0), 16, 1),
            ShadowParams(QPoint(0, -2), 8, 0.4)),
        // Medium
        CompositeShadowParams(
            QPoint(0, 8),
            ShadowParams(QPoint(0, 0), 32, 0.9),
            ShadowParams(QPoint(0, -4), 16, 0.3)),
        // Large
        CompositeShadowParams(
            QPoint(0, 12),
            ShadowParams(QPoint(0, 0), 48, 0.8),
            ShadowParams(QPoint(0, -6), 24, 0.2)),
        // Very large
        CompositeShadowParams(
            QPoint(0, 16),
            ShadowParams(QPoint(0, 0), 64, 0.7),
            ShadowParams(QPoint(0, -8), 32, 0.1))};

    inline CompositeShadowParams lookupShadowParams(int size)
    {
        switch (size)
        {
        case SierraBreezeModern::InternalSettings::ShadowNone:
            return s_shadowParams[0];
        case SierraBreezeModern::InternalSettings::ShadowSmall:
            return s_shadowParams[1];
        case SierraBreezeModern::InternalSettings::ShadowMedium:
            return s_shadowParams[2];
        case SierraBreezeModern::InternalSettings::ShadowLarge:
            return s_shadowParams[3];
        case SierraBreezeModern::InternalSettings::ShadowVeryLarge:
            return s_shadowParams[4];
        default:
            // Fallback to the Large size.
            return s_shadowParams[3];
        }
    }

    inline CompositeShadowParams lookupShadowParamsInactiveWindows(int size)
    {
        switch (size)
        {
        case SierraBreezeModern::InternalSettings::ShadowNoneInactiveWindows:
            return s_shadowParams[0];
        case SierraBreezeModern::InternalSettings::ShadowSmallInactiveWindows:
            return s_shadowParams[1];
        case SierraBreezeModern::InternalSettings::ShadowMediumInactiveWindows:
            return s_shadowParams[2];
        case SierraBreezeModern::InternalSettings::ShadowLargeInactiveWindows:
            return s_shadowParams[3];
        case SierraBreezeModern::InternalSettings::ShadowVeryLargeInactiveWindows:
            return s_shadowParams[4];
        default:
            // Fallback to the Large size.
            return s_shadowParams[3];
        }
    }
}

namespace SierraBreezeModern
{

    using KDecoration3::ColorGroup;
    using KDecoration3::ColorRole;

    //________________________________________________________________
    static int g_sDecoCount = 0;
    static int g_shadowSizeEnum = InternalSettings::ShadowLarge;
    static int g_shadowStrength = 255;
    static QColor g_shadowColor = Qt::black;
    static std::shared_ptr<KDecoration3::DecorationShadow> g_sShadow;
    static bool g_specificShadowsInactiveWindows = false;
    static int g_shadowSizeEnumInactiveWindows = InternalSettings::ShadowLarge;
    static int g_shadowStrengthInactiveWindows = 255;
    static QColor g_shadowColorInactiveWindows = Qt::black;

    //________________________________________________________________
    Decoration::Decoration(QObject *parent, const QVariantList &args)
        : KDecoration3::Decoration(parent, args), m_animation(new QVariantAnimation(this))
    {
        g_sDecoCount++;
    }

    //________________________________________________________________
    Decoration::~Decoration()
    {
        g_sDecoCount--;
        if (g_sDecoCount == 0)
        {
            // last deco destroyed, clean up shadow
            g_sShadow.reset();
        }

        deleteSizeGrip();
    }

    //________________________________________________________________
    void Decoration::setOpacity(qreal value)
    {
        if (m_opacity == value)
            return;
        m_opacity = value;
        update();

        if (m_sizeGrip)
            m_sizeGrip->update();
    }

    //________________________________________________________________
    QColor Decoration::titleBarColor() const
    {
        QColor titleBarColor(this->rawTitleBarColor());
        QColor outlineColor(this->outlineColor());

        auto c(window());
        if (drawBackgroundGradient()) // && c->isActive() )
        {
            if (c->isActive())
            {
                if (qGray(titleBarColor.rgb()) > 69)
                {
                    if (outlineColor.isValid())
                        titleBarColor = titleBarColor.darker(115);
                }
                else
                {
                    if (outlineColor.isValid())
                        titleBarColor = titleBarColor.lighter(115);
                }
            }
            else
            {
                if (qGray(titleBarColor.rgb()) > 69)
                {
                    if (outlineColor.isValid())
                        titleBarColor = titleBarColor.darker(110);
                }
                else
                {
                    if (outlineColor.isValid())
                        titleBarColor = titleBarColor.lighter(110);
                }
            }
        }
        else if (outlineColor.isValid() && c->isActive())
        {
            if (qGray(titleBarColor.rgb()) > 69)
                titleBarColor = titleBarColor.darker(115);
            else
                titleBarColor = titleBarColor.lighter(115);
        }
        else if (outlineColor.isValid())
        {
            if (qGray(titleBarColor.rgb()) > 69)
                titleBarColor = titleBarColor.darker(110);
            else
                titleBarColor = titleBarColor.lighter(110);
        }
        return titleBarColor;
    }

    //________________________________________________________________
    QColor Decoration::outlineColor() const
    {
        if (!m_internalSettings->drawTitleBarSeparator())
            return QColor();

        QColor titleBarColor(rawTitleBarColor());

        uint r = qRed(titleBarColor.rgb());
        uint g = qGreen(titleBarColor.rgb());
        uint b = qBlue(titleBarColor.rgb());

        qreal colorConditional = 0.299 * static_cast<qreal>(r) + 0.587 * static_cast<qreal>(g) + 0.114 * static_cast<qreal>(b);

        QColor outlineColor;
        if (colorConditional > 69) // 255 -186
            outlineColor = titleBarColor.darker(140);
        else
            outlineColor = titleBarColor.lighter(140);

        return outlineColor;
    }

    //________________________________________________________________
    QColor Decoration::rawTitleBarColor() const
    {
        auto c = window();
        QColor titleBarColor;

        if (!matchColorForTitleBar())
        {
            if (m_animation->state() == QAbstractAnimation::Running)
            {
                titleBarColor = KColorUtils::mix(
                    c->color(ColorGroup::Inactive, ColorRole::TitleBar),
                    c->color(ColorGroup::Active, ColorRole::TitleBar),
                    m_opacity);
            }
            else
                titleBarColor = c->color(c->isActive() ? ColorGroup::Active : ColorGroup::Inactive, ColorRole::TitleBar);
        }
        else
        {
            titleBarColor = c->palette().color(QPalette::Window);
        }
        titleBarColor.setAlpha(titleBarAlpha());
        return titleBarColor;
    }

    //________________________________________________________________
    QColor Decoration::fontColor() const
    {
        auto c = window();

        if (systemForegroundColor())
        {
            if (m_animation->state() == QAbstractAnimation::Running)
            {
                return KColorUtils::mix(
                    c->color(ColorGroup::Inactive, ColorRole::Foreground),
                    c->color(ColorGroup::Active, ColorRole::Foreground),
                    m_opacity);
            }
            else
            {
                return c->color(c->isActive() ? ColorGroup::Active : ColorGroup::Inactive, ColorRole::Foreground);
            }
        }
        else
        {
            QColor darkTextColor(!c->isActive() && matchColorForTitleBar() ? QColor(81, 102, 107) : QColor(34, 45, 50));
            QColor lightTextColor(!c->isActive() && matchColorForTitleBar() ? QColor(192, 193, 194) : QColor(250, 251, 252));

            QColor titleBarColor = this->titleBarColor();

            uint r = qRed(titleBarColor.rgb());
            uint g = qGreen(titleBarColor.rgb());
            uint b = qBlue(titleBarColor.rgb());

            // modified from https://stackoverflow.com/questions/3942878/how-to-decide-font-color-in-white-or-black-depending-on-background-color
            // qreal titleBarLuminance = (0.2126 * static_cast<qreal>(r) + 0.7152 * static_cast<qreal>(g) + 0.0722 * static_cast<qreal>(b)) / 255.;
            // if ( titleBarLuminance >  sqrt(1.05 * 0.05) - 0.05 )
            qreal colorConditional = 0.299 * static_cast<qreal>(r) + 0.587 * static_cast<qreal>(g) + 0.114 * static_cast<qreal>(b);
            if (colorConditional > 186 || g > 186) // ( colorConditional > 186 ) // if ( colorConditional > 150 )
                return darkTextColor;
            else
                return lightTextColor;
        }
    }

    //________________________________________________________________
    void Decoration::setButtonHovered(bool value)
    {
        if (m_buttonHovered == value)
        {
            return;
        }
        m_buttonHovered = value;
        emit buttonHoveredChanged();
    }

    //________________________________________________________________
    void Decoration::hoverMoveEvent(QHoverEvent *event)
    {
        if (objectName() != "applet-window-buttons")
        {
            const bool groupContains = m_leftButtons->geometry().contains(event->position()) || m_rightButtons->geometry().contains(event->position());
            setButtonHovered(groupContains);
        }

        KDecoration3::Decoration::hoverMoveEvent(event);
    }

    //________________________________________________________________
    bool Decoration::init()
    {
        auto c = window();

        // active state change animation
        // It is important start and end value are of the same type, hence 0.0 and not just 0
        m_animation->setStartValue(0.0);
        m_animation->setEndValue(1.0);
        // Linear to have the same easing as Breeze animations
        m_animation->setEasingCurve(QEasingCurve::Linear);
        connect(m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant &value)
                { setOpacity(value.toReal()); });

        reconfigure();
        auto s = settings();
        connect(s.get(), &KDecoration3::DecorationSettings::borderSizeChanged, this, &Decoration::recalculateBorders);

        // a change in font might cause the borders to change
        connect(s.get(), &KDecoration3::DecorationSettings::fontChanged, this, &Decoration::recalculateBorders); // recalculateBorders();
        connect(s.get(), &KDecoration3::DecorationSettings::spacingChanged, this, &Decoration::recalculateBorders);

        // buttons
        connect(s.get(), &KDecoration3::DecorationSettings::spacingChanged, this, &Decoration::updateButtonsGeometryDelayed);
        connect(s.get(), &KDecoration3::DecorationSettings::decorationButtonsLeftChanged, this, &Decoration::updateButtonsGeometryDelayed);
        connect(s.get(), &KDecoration3::DecorationSettings::decorationButtonsRightChanged, this, &Decoration::updateButtonsGeometryDelayed);

        // full reconfiguration
        connect(s.get(), &KDecoration3::DecorationSettings::reconfigured, SettingsProvider::self(), &SettingsProvider::reconfigure, Qt::UniqueConnection);
        connect(s.get(), &KDecoration3::DecorationSettings::reconfigured, this, &Decoration::reconfigure);
        connect(s.get(), &KDecoration3::DecorationSettings::reconfigured, this, &Decoration::updateButtonsGeometryDelayed);

        connect(c, &KDecoration3::DecoratedWindow::sizeChanged, this, &Decoration::updateWindowShape);
        connect(c, &KDecoration3::DecoratedWindow::widthChanged, this, &Decoration::updateTitleBar);
        connect(c, &KDecoration3::DecoratedWindow::maximizedChanged, this, &Decoration::recalculateBorders);
        connect(c, &KDecoration3::DecoratedWindow::adjacentScreenEdgesChanged, this, &Decoration::recalculateBorders);
        connect(c, &KDecoration3::DecoratedWindow::maximizedHorizontallyChanged, this, &Decoration::recalculateBorders);
        connect(c, &KDecoration3::DecoratedWindow::maximizedVerticallyChanged, this, &Decoration::recalculateBorders);
        connect(c, &KDecoration3::DecoratedWindow::shadedChanged, this, &Decoration::recalculateBorders);
        connect(c, &KDecoration3::DecoratedWindow::captionChanged, this,
                [this]()
                {
                    // update the caption area
                    update(titleBar());
                });

        connect(c, &KDecoration3::DecoratedWindow::activeChanged, this, &Decoration::updateAnimationState);
        connect(c, &KDecoration3::DecoratedWindow::activeChanged, this, &Decoration::createShadow);

        connect(c, &KDecoration3::DecoratedWindow::widthChanged, this, &Decoration::updateButtonsGeometry);
        connect(c, &KDecoration3::DecoratedWindow::maximizedChanged, this, &Decoration::updateButtonsGeometry);
        connect(c, &KDecoration3::DecoratedWindow::adjacentScreenEdgesChanged, this, &Decoration::updateButtonsGeometry);
        connect(c, &KDecoration3::DecoratedWindow::shadedChanged, this, &Decoration::updateButtonsGeometry);

        createButtons();
        createShadow();

        return true;
    }

    //________________________________________________________________
    void Decoration::updateTitleBar()
    {
        auto s = settings();
        const bool maximized = isMaximized();
        const qreal x = maximized ? 0 : s->largeSpacing() * Metrics::TitleBar_SideMargin;
        const qreal y = maximized ? 0 : s->smallSpacing() * Metrics::TitleBar_TopMargin;
        setTitleBar(titleBarRect(rect(), borderTop()).adjusted(x, y, -x, 0));
    }

    //________________________________________________________________
    void Decoration::updateAnimationState()
    {
        if (m_internalSettings->animationsEnabled())
        {

            auto c = window();
            m_animation->setDirection(c->isActive() ? QAbstractAnimation::Forward : QAbstractAnimation::Backward);
            if (m_animation->state() != QAbstractAnimation::Running)
                m_animation->start();
        }
        else
        {

            update();
        }
    }

    //________________________________________________________________
    void Decoration::updateShadow()
    {
        auto c = window();

        if (!g_specificShadowsInactiveWindows || c->isActive())
            updateActiveShadow();
        else
            updateInactiveShadow();
    }

    //________________________________________________________________
    void Decoration::updateActiveShadow()
    {

        CompositeShadowParams params;
        params = lookupShadowParams(g_shadowSizeEnum);

        if (params.isNone())
        {
            g_sShadow.reset();
            setShadow(g_sShadow);
            return;
        }

        auto withOpacity = [](const QColor &color, qreal opacity) -> QColor
        {
            QColor c(color);
            c.setAlphaF(opacity);
            return c;
        };

        const auto s = settings();

        const QSize boxSize = BoxShadowRenderer::calculateMinimumBoxSize(2 * s->smallSpacing() * params.shadow1.radius)
                                  .expandedTo(BoxShadowRenderer::calculateMinimumBoxSize(2 * s->smallSpacing() * params.shadow2.radius));

        BoxShadowRenderer shadowRenderer;
        shadowRenderer.setBorderRadius(0.5 * s->smallSpacing() * (m_internalSettings->cornerRadius() + 0.5));
        shadowRenderer.setBoxSize(boxSize);

        const qreal strength = static_cast<qreal>(g_shadowStrength) / 255.0;
        shadowRenderer.addShadow(params.shadow1.offset, params.shadow1.radius,
                                 withOpacity(g_shadowColor, params.shadow1.opacity * strength));
        shadowRenderer.addShadow(params.shadow2.offset, params.shadow2.radius,
                                 withOpacity(g_shadowColor, params.shadow2.opacity * strength));

        QImage shadowTexture = shadowRenderer.render();

        QPainter painter(&shadowTexture);
        painter.setRenderHint(QPainter::Antialiasing);

        const QRect outerRect = shadowTexture.rect();

        QRect boxRect(QPoint(0, 0), boxSize);
        boxRect.moveCenter(outerRect.center());

        // Mask out inner rect.
        const QMargins padding = QMargins(
            boxRect.left() - outerRect.left() - Metrics::Shadow_Overlap - params.offset.x(),
            boxRect.top() - outerRect.top() - Metrics::Shadow_Overlap - params.offset.y(),
            outerRect.right() - boxRect.right() - Metrics::Shadow_Overlap + params.offset.x(),
            outerRect.bottom() - boxRect.bottom() - Metrics::Shadow_Overlap + params.offset.y());
        const QRect innerRect = outerRect - padding;

        painter.setPen(Qt::NoPen);
        painter.setBrush(Qt::black);
        painter.setCompositionMode(QPainter::CompositionMode_DestinationOut);
        painter.drawRoundedRect(
            innerRect,
            0.5 * s->smallSpacing() * (m_internalSettings->cornerRadius() + 0.5),
            0.5 * s->smallSpacing() * (m_internalSettings->cornerRadius() + 0.5));

        // Draw outline.
        // painter.setPen(withOpacity(g_shadowColor, 0.2 * strength));
        // painter.setBrush(Qt::NoBrush);
        // painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
        // painter.drawRoundedRect(
        //     innerRect,
        //     0.5*s->smallSpacing()*(m_internalSettings->cornerRadius() - 0.5),
        //     0.5*s->smallSpacing()*(m_internalSettings->cornerRadius() - 0.5));

        painter.end();

        g_sShadow = std::make_shared<KDecoration3::DecorationShadow>();
        g_sShadow->setPadding(padding);
        g_sShadow->setInnerShadowRect(QRect(outerRect.center(), QSize(1, 1)));
        g_sShadow->setShadow(shadowTexture);

        setShadow(g_sShadow);
    }

    //________________________________________________________________
    void Decoration::updateInactiveShadow()
    {

        CompositeShadowParams params;
        params = lookupShadowParamsInactiveWindows(g_shadowSizeEnumInactiveWindows);

        if (params.isNone())
        {
            g_sShadow.reset();
            setShadow(g_sShadow);
            return;
        }

        auto withOpacity = [](const QColor &color, qreal opacity) -> QColor
        {
            QColor c(color);
            c.setAlphaF(opacity);
            return c;
        };

        const auto s = settings();

        const QSize boxSize = BoxShadowRenderer::calculateMinimumBoxSize(2 * s->smallSpacing() * params.shadow1.radius)
                                  .expandedTo(BoxShadowRenderer::calculateMinimumBoxSize(2 * s->smallSpacing() * params.shadow2.radius));

        BoxShadowRenderer shadowRenderer;
        shadowRenderer.setBorderRadius(0.5 * s->smallSpacing() * (m_internalSettings->cornerRadius() + 0.5));
        shadowRenderer.setBoxSize(boxSize);

        const qreal strength = static_cast<qreal>(g_shadowStrengthInactiveWindows) / 255.0;
        shadowRenderer.addShadow(params.shadow1.offset, params.shadow1.radius,
                                 withOpacity(g_shadowColorInactiveWindows, params.shadow1.opacity * strength));
        shadowRenderer.addShadow(params.shadow2.offset, params.shadow2.radius,
                                 withOpacity(g_shadowColorInactiveWindows, params.shadow2.opacity * strength));

        QImage shadowTexture = shadowRenderer.render();

        QPainter painter(&shadowTexture);
        painter.setRenderHint(QPainter::Antialiasing);

        const QRect outerRect = shadowTexture.rect();

        QRect boxRect(QPoint(0, 0), boxSize);
        boxRect.moveCenter(outerRect.center());

        // Mask out inner rect.
        const QMargins padding = QMargins(
            boxRect.left() - outerRect.left() - Metrics::Shadow_Overlap - params.offset.x(),
            boxRect.top() - outerRect.top() - Metrics::Shadow_Overlap - params.offset.y(),
            outerRect.right() - boxRect.right() - Metrics::Shadow_Overlap + params.offset.x(),
            outerRect.bottom() - boxRect.bottom() - Metrics::Shadow_Overlap + params.offset.y());
        const QRect innerRect = outerRect - padding;

        painter.setPen(Qt::NoPen);
        painter.setBrush(Qt::black);
        painter.setCompositionMode(QPainter::CompositionMode_DestinationOut);
        painter.drawRoundedRect(
            innerRect,
            0.5 * s->smallSpacing() * (m_internalSettings->cornerRadius() + 0.5),
            0.5 * s->smallSpacing() * (m_internalSettings->cornerRadius() + 0.5));

        // Draw outline.
        // painter.setPen(withOpacity(g_shadowColorInactiveWindows, 0.2 * strength));
        // painter.setBrush(Qt::NoBrush);
        // painter.setCompositionMode(QPainter::CompositionMode_SourceOver);
        // painter.drawRoundedRect(
        //     innerRect,
        //     0.5*s->smallSpacing()*(m_internalSettings->cornerRadius() - 0.5),
        //     0.5*s->smallSpacing()*(m_internalSettings->cornerRadius() - 0.5));

        painter.end();

        g_sShadow = std::make_shared<KDecoration3::DecorationShadow>();
        g_sShadow->setPadding(padding);
        g_sShadow->setInnerShadowRect(QRect(outerRect.center(), QSize(1, 1)));
        g_sShadow->setShadow(shadowTexture);

        setShadow(g_sShadow);
    }

    //________________________________________________________________
    void Decoration::updateSizeGripVisibility()
    {
        auto c = window();
        if (m_sizeGrip)
        {
            m_sizeGrip->setVisible(c->isResizeable() && !isMaximized() && !c->isShaded());
        }
    }

    //________________________________________________________________
    int Decoration::borderSize(bool bottom) const
    {
        const int baseSize = settings()->smallSpacing();
        if (m_internalSettings && (m_internalSettings->mask() & BorderSize))
        {
            switch (m_internalSettings->borderSize())
            {
            case InternalSettings::BorderNone:
                return 0;
            case InternalSettings::BorderNoSides:
                return bottom ? qMax(4, baseSize) : 0;
            default:
            case InternalSettings::BorderTiny:
                return 1;
            case InternalSettings::BorderNormal:
                return bottom ? qMax(4, baseSize) : baseSize;
            case InternalSettings::BorderLarge:
                return baseSize * 2;
            case InternalSettings::BorderVeryLarge:
                return baseSize * 3;
            case InternalSettings::BorderHuge:
                return baseSize * 4;
            case InternalSettings::BorderVeryHuge:
                return baseSize * 5;
            case InternalSettings::BorderOversized:
                return baseSize * 6;
            }
        }
        else
        {

            switch (settings()->borderSize())
            {
            case KDecoration3::BorderSize::None:
                return 0;
            case KDecoration3::BorderSize::NoSides:
                return bottom ? qMax(4, baseSize) : 0;
            default:
            case KDecoration3::BorderSize::Tiny:
                return 1;
            case KDecoration3::BorderSize::Normal:
                return bottom ? qMax(4, baseSize) : baseSize;
            case KDecoration3::BorderSize::Large:
                return baseSize * 2;
            case KDecoration3::BorderSize::VeryLarge:
                return baseSize * 3;
            case KDecoration3::BorderSize::Huge:
                return baseSize * 4;
            case KDecoration3::BorderSize::VeryHuge:
                return baseSize * 5;
            case KDecoration3::BorderSize::Oversized:
                return baseSize * 6;
            }
        }
    }

    //________________________________________________________________
    void Decoration::reconfigure()
    {

        m_internalSettings = SettingsProvider::self()->internalSettings(this);

        // animation
        m_animation->setDuration(m_internalSettings->animationsDuration());

        // borders
        recalculateBorders();

        // shadow
        createShadow();

        // size grip
        if (borderSize() <= 1 && m_internalSettings->drawSizeGrip())
            createSizeGrip();
        else
            deleteSizeGrip();
    }

    //________________________________________________________________
    void Decoration::recalculateBorders()
    {
        auto c = window();
        auto s = settings();

        // left, right and bottom borders
        const int left = isLeftEdge() ? 0 : borderSize();
        const int right = isRightEdge() ? 0 : borderSize();
        const int bottom = (c->isShaded() || isBottomEdge()) ? 0 : borderSize(true);

        int top = 0;
        if (hideTitleBar())
            top = bottom;
        else
        {

            QFontMetrics fm(s->font());
            top += qMax(fm.height(), buttonHeight());

            // padding below
            // extra pixel is used for the active window outline
            const int baseSize = s->smallSpacing();
            top += baseSize * Metrics::TitleBar_BottomMargin + m_internalSettings->buttonPadding(); // + 1;

            // padding above
            top += baseSize * TitleBar_TopMargin + m_internalSettings->buttonPadding();
        }

        setBorders(QMargins(left, top, right, bottom));

        // extended sizes
        const int extSize = s->largeSpacing();
        int extHSides = 0;
        int extVSides = 0;
        if (borderSize() <= 1)
        {
            if (!isMaximizedHorizontally())
                extHSides = extSize;
            if (!isMaximizedVertically())
                extVSides = extSize;
        }

        setResizeOnlyBorders(QMargins(extHSides, extVSides, extHSides, extVSides));
        updateTitleBar();
        updateWindowShape();
    }

    //________________________________________________________________
    void Decoration::createButtons()
    {
        m_leftButtons = new KDecoration3::DecorationButtonGroup(KDecoration3::DecorationButtonGroup::Position::Left, this, &Button::create);
        m_rightButtons = new KDecoration3::DecorationButtonGroup(KDecoration3::DecorationButtonGroup::Position::Right, this, &Button::create);
        updateButtonsGeometryDelayed(); // Calling delayed function because borderTop() is signaling 0 initially.
    }

    void Decoration::updateWindowShape()
    {
        const auto s = settings();
        const auto c = window();
        Qt::Edges edges;
        if (isLeftEdge())
            edges |= Qt::LeftEdge;
        if (isRightEdge())
            edges |= Qt::RightEdge;
        if (isTopEdge())
            edges |= Qt::TopEdge;
        if (isBottomEdge())
            edges |= Qt::BottomEdge;

        const qreal radius = s->isAlphaChannelSupported() ? qMax(0, m_internalSettings->cornerRadius()) : 0;
        const bool roundClient = SBM_HAVE_BORDER_RADIUS && !hideTitleBar() && hasNoBorders()
            && m_internalSettings->roundedBottomCorners();
        const auto corners = windowCorners(radius, edges, c->isMaximized(),
                                           m_internalSettings->roundedTopCornersWhenMaximized(),
                                           roundClient || borderBottom() > 0 || c->isShaded());
        m_windowPath = corners.path(rect());
#if SBM_HAVE_BORDER_RADIUS
        // KWin clips the client. The decoration paints the title itself.
        setBorderRadius(KDecoration3::BorderRadius(0, 0, roundClient ? corners.bottomRight : 0,
                                                  roundClient ? corners.bottomLeft : 0));
#endif
        if (titleBarAlpha() == 255)
            setBlurRegion(QRegion());
        else
            setBlurRegion(QRegion(m_windowPath.toFillPolygon().toPolygon()));
    }

    //________________________________________________________________
    void Decoration::updateButtonsGeometryDelayed()
    {
        QTimer::singleShot(0, this, &Decoration::updateButtonsGeometry);
    }

    //________________________________________________________________
    void Decoration::updateButtonsGeometry()
    {
        const auto s = settings();

        // adjust button position
        const int bWidth = buttonHeight();
        const int bHeight = bWidth + (isTopEdge() ? s->smallSpacing() * Metrics::TitleBar_TopMargin : 0);
        const int verticalOffset = (isTopEdge() ? s->smallSpacing() * Metrics::TitleBar_TopMargin : 0) + (captionHeight() - buttonHeight()) / 2;
        foreach (const QPointer<KDecoration3::DecorationButton> &button, m_leftButtons->buttons() + m_rightButtons->buttons())
        {
            button->setGeometry(QRectF(QPoint(0, 0), QSizeF(bWidth, bHeight)));
            static_cast<Button *>(button.data())->setIconSize(QSize(bWidth, bWidth));
        }

        // padding
        const double vPadding = isTopEdge() ? 0 : s->smallSpacing() * Metrics::TitleBar_TopMargin;
        const double hPadding = s->smallSpacing() * Metrics::TitleBar_SideMargin;
        const double hMargin = 0.5 * s->smallSpacing() * m_internalSettings->buttonPadding() + 0.5 * s->smallSpacing() * m_internalSettings->hOffset();

        // left buttons
        if (!m_leftButtons->buttons().isEmpty())
        {

            // spacing (use our own spacing instead of s->smallSpacing()*Metrics::TitleBar_ButtonSpacing)
            m_leftButtons->setSpacing(0.5 * s->smallSpacing() * m_internalSettings->buttonSpacing());

            if (isLeftEdge())
            {
                // add offsets on the side buttons, to preserve padding, but satisfy Fitts law
                auto button = static_cast<Button *>(m_leftButtons->buttons().front());
                button->setGeometry(QRectF(QPoint(0, 0), QSizeF(bWidth + hPadding, bHeight)));
                button->setFlag(Button::FlagFirstInList);

                m_leftButtons->setPos(QPointF(hMargin, verticalOffset + vPadding));
            }
            else
                m_leftButtons->setPos(QPointF(hMargin + borderLeft(), verticalOffset + vPadding));
        }

        // right buttons
        if (!m_rightButtons->buttons().isEmpty())
        {

            // spacing (use our own spacing instead of s->smallSpacing()*Metrics::TitleBar_ButtonSpacing)
            m_rightButtons->setSpacing(0.5 * s->smallSpacing() * m_internalSettings->buttonSpacing());

            if (isRightEdge())
            {

                auto button = static_cast<Button *>(m_rightButtons->buttons().back());
                button->setGeometry(QRectF(QPoint(0, 0), QSizeF(bWidth + hPadding, bHeight)));
                button->setFlag(Button::FlagLastInList);

                m_rightButtons->setPos(QPointF(size().width() - m_rightButtons->geometry().width() - hMargin, verticalOffset + vPadding));
            }
            else
                m_rightButtons->setPos(QPointF(size().width() - m_rightButtons->geometry().width() - hMargin - borderRight(), verticalOffset + vPadding));
        }

        update();
    }

    //________________________________________________________________
    void Decoration::paint(QPainter *painter, const QRectF &repaintRegion)
    {
        const QColor color = titleBarColor();
        const QRectF title = titleBarRect(rect(), borderTop());
        const QRectF frame = hideTitleBar() ? rect() : rect().adjusted(0, borderTop(), 0, 0);
        if (!window()->isShaded() && (borderLeft() || borderRight() || borderBottom() || hideTitleBar())
            && frame.intersects(repaintRegion))
        {
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing);
            painter->setClipRect(frame, Qt::IntersectClip);
            painter->setBrush(color);
            painter->setPen(borderSize() == 0 ? color : color.darker(125));
            painter->drawPath(m_windowPath);
            painter->restore();
        }

        if (!hideTitleBar() && title.intersects(repaintRegion))
            paintTitleBar(painter, repaintRegion);

        if (hasBorders())
        {
            painter->save();
            painter->setRenderHint(QPainter::Antialiasing);
            painter->setBrush(Qt::NoBrush);
            painter->setPen(color.darker(125));
            painter->drawPath(m_windowPath);
            painter->restore();
        }
    }

    //________________________________________________________________
    void Decoration::paintTitleBar(QPainter *painter, const QRectF &repaintRegion)
    {
        const QRectF titleRect = titleBarRect(rect(), borderTop());
        auto c = window();
        QColor outlineColor(this->outlineColor());
        QColor titleBarColor = this->titleBarColor();

        painter->save();
        painter->setPen(Qt::NoPen);

        // render a linear gradient on title area
        if (drawBackgroundGradient())
        {
            QLinearGradient gradient(0, 0, 0, titleRect.height());
            int b = m_internalSettings->gradientOverride() > -1 ? m_internalSettings->gradientOverride() : m_internalSettings->backgroundGradientIntensity();
            if (!c->isActive())
                b *= 0.5;
            b = qBound(0, b, 100);
            gradient.setColorAt(0.0, titleBarColor.lighter(100 + b));
            gradient.setColorAt(1.0, titleBarColor);
            painter->setBrush(gradient);
        }
        else
            painter->setBrush(titleBarColor);

        auto s = settings();
        painter->setRenderHint(QPainter::Antialiasing);
        painter->setClipRect(titleRect, Qt::IntersectClip);
        painter->drawPath(m_windowPath);

        if (!c->isShaded() && !hideTitleBar() && outlineColor.isValid())
        {
            // outline
            painter->setRenderHint(QPainter::Antialiasing, false);
            painter->setBrush(Qt::NoBrush);
            QPen pen(outlineColor);
            pen.setWidth(1);
            painter->setPen(pen);
            const qreal y = titleRect.bottom() - 0.5;
            painter->drawLine(QPointF(borderLeft(), y), QPointF(titleRect.right() - borderRight(), y));
        }

        painter->restore();

        m_leftButtons->paint(painter, repaintRegion);
        m_rightButtons->paint(painter, repaintRegion);

        const auto [bounds, alignment] = captionRect();
        if (bounds.isEmpty() || !bounds.intersects(repaintRegion))
            return;

        painter->save();
        painter->setFont(s->font());
        painter->setPen(fontColor());
        const QFontMetricsF metrics(painter->font(), painter->device());
        const QString caption = metrics.elidedText(c->caption(), Qt::ElideMiddle, bounds.width());
        painter->drawText(bounds, alignment | Qt::TextSingleLine | Qt::AlignAbsolute, caption);
        painter->restore();
    }

    //________________________________________________________________
    int Decoration::buttonHeight() const
    {
        const double baseSize = settings()->gridUnit();
        switch (m_internalSettings->buttonSize())
        {
        case InternalSettings::ButtonTiny:
            return baseSize;
        case InternalSettings::ButtonSmall:
            return baseSize * 1.5;
        default:
        case InternalSettings::ButtonDefault:
            return baseSize * 2;
        case InternalSettings::ButtonLarge:
            return baseSize * 2.5;
        case InternalSettings::ButtonVeryLarge:
            return baseSize * 3.5;
        }
    }

    //________________________________________________________________
    int Decoration::captionHeight() const
    {
        int border = borderTop();
        // set border a minimum value if it is 0,
        // to avoid buttons being overflowed 
        if (border < settings()->smallSpacing() * (Metrics::TitleBar_BottomMargin + Metrics::TitleBar_TopMargin))
        {
            border = settings()->smallSpacing() * (Metrics::TitleBar_BottomMargin + Metrics::TitleBar_TopMargin);
        }
        return hideTitleBar() ? border : border - settings()->smallSpacing() * (Metrics::TitleBar_BottomMargin + Metrics::TitleBar_TopMargin);
    }

    //________________________________________________________________
    QPair<QRectF, Qt::Alignment> Decoration::captionRect() const
    {
        const auto s = settings();
        const qreal spacing = s->smallSpacing();
        const qreal gap = spacing * (qreal(Metrics::TitleBar_SideMargin) + 0.5 * m_internalSettings->buttonPadding());
        const QRectF fullRect(0, s->smallSpacing() * Metrics::TitleBar_TopMargin, size().width(), captionHeight());
        const auto area = fullRect.adjusted(borderLeft(), 0, -borderRight(), 0);
        const auto bounds = captionBounds(area, m_leftButtons->geometry(), m_rightButtons->geometry(),
                                          gap, 0.5 * spacing * m_internalSettings->hOffset());

        switch (m_internalSettings->titleAlignment())
        {
        case InternalSettings::AlignLeft:
            return {bounds, Qt::AlignVCenter | Qt::AlignLeft};
        case InternalSettings::AlignRight:
            return {bounds, Qt::AlignVCenter | Qt::AlignRight};
        case InternalSettings::AlignCenter:
            return {bounds, Qt::AlignCenter};
        default:
        case InternalSettings::AlignCenterFullWidth:
        {
            const qreal halfWidth = s->fontMetrics().horizontalAdvance(window()->caption()) / 2;
            const qreal center = fullRect.center().x();
            if (center - halfWidth < bounds.left())
                return {bounds, Qt::AlignVCenter | Qt::AlignLeft};
            if (center + halfWidth > bounds.right())
                return {bounds, Qt::AlignVCenter | Qt::AlignRight};
            return {fullRect, Qt::AlignCenter};
        }
        }
    }

    //________________________________________________________________
    void Decoration::createShadow()
    {
        if (!g_sShadow)
        {
            g_shadowSizeEnum = m_internalSettings->shadowSize();
            g_shadowStrength = m_internalSettings->shadowStrength();
            g_shadowColor = m_internalSettings->shadowColor();
            g_specificShadowsInactiveWindows = m_internalSettings->specificShadowsInactiveWindows();
            g_shadowSizeEnumInactiveWindows = m_internalSettings->shadowSizeInactiveWindows();
            g_shadowStrengthInactiveWindows = m_internalSettings->shadowStrengthInactiveWindows();
            g_shadowColorInactiveWindows = m_internalSettings->shadowColorInactiveWindows();

            updateShadow();
        }
        else if (g_shadowSizeEnum != m_internalSettings->shadowSize() || g_shadowStrength != m_internalSettings->shadowStrength() || g_shadowColor != m_internalSettings->shadowColor())
        {
            g_shadowSizeEnum = m_internalSettings->shadowSize();
            g_shadowStrength = m_internalSettings->shadowStrength();
            g_shadowColor = m_internalSettings->shadowColor();

            updateActiveShadow();
        }
        else if (g_specificShadowsInactiveWindows != m_internalSettings->specificShadowsInactiveWindows() || g_shadowSizeEnumInactiveWindows != m_internalSettings->shadowSizeInactiveWindows() || g_shadowStrengthInactiveWindows != m_internalSettings->shadowStrengthInactiveWindows() || g_shadowColorInactiveWindows != m_internalSettings->shadowColorInactiveWindows())
        {
            g_specificShadowsInactiveWindows = m_internalSettings->specificShadowsInactiveWindows();
            g_shadowSizeEnumInactiveWindows = m_internalSettings->shadowSizeInactiveWindows();
            g_shadowStrengthInactiveWindows = m_internalSettings->shadowStrengthInactiveWindows();
            g_shadowColorInactiveWindows = m_internalSettings->shadowColorInactiveWindows();

            updateInactiveShadow();
        }
        else
            updateShadow();
    }

    //_________________________________________________________________
    void Decoration::createSizeGrip()
    {

        // do nothing if size grip already exist
        if (m_sizeGrip)
            return;

#if SBM_HAVE_X11
        if (!QX11Info::isPlatformX11())
            return;

        // access client
        auto c = window();
        if (!c)
            return;
        //  Commenting out this condition as this property has been dropped since plasma 6.3.
        // if (c->windowId() != 0)
        // {
        m_sizeGrip = new SizeGrip(this);
        connect(c, &KDecoration3::DecoratedWindow::maximizedChanged, this, &Decoration::updateSizeGripVisibility);
        connect(c, &KDecoration3::DecoratedWindow::shadedChanged, this, &Decoration::updateSizeGripVisibility);
        connect(c, &KDecoration3::DecoratedWindow::resizeableChanged, this, &Decoration::updateSizeGripVisibility);
        // }
#endif
    }

    //_________________________________________________________________
    void Decoration::deleteSizeGrip()
    {
        if (m_sizeGrip)
        {
            m_sizeGrip->deleteLater();
            m_sizeGrip = nullptr;
        }
    }

} // namespace

#include "sbmdecoration.moc"
