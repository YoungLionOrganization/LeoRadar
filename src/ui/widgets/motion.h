#pragma once

#include <QApplication>
#include <QStackedWidget>
#include <QPointer>
#include <QPainter>
#include <QPixmap>
#include <QVariantAnimation>
#include <QResizeEvent>
#include <QHideEvent>
#include <QAbstractButton>
#include <QPalette>
#include <QEasingCurve>
#include <QColor>
#include <QtMath>
#include <utility>

// Finite paint-only transitions. They never change the layout, focus or model.
namespace Motion {
inline bool reduced() { return qApp && qApp->property("leoradarReduceMotion").toBool(); }

class Overlay final : public QWidget {
public:
    explicit Overlay(QWidget *parent, QPixmap outgoing = {})
        : QWidget(parent), m_outgoing(std::move(outgoing))
    {
        setObjectName("MotionOverlay");
        setAttribute(Qt::WA_TransparentForMouseEvents);
        setAttribute(Qt::WA_NoSystemBackground);
        setFocusPolicy(Qt::NoFocus);
        m_animation.setStartValue(0.0);
        m_animation.setEndValue(1.0);
        m_animation.setDuration(m_outgoing.isNull() ? 240 : 190);
        m_animation.setEasingCurve(QEasingCurve::OutCubic);
        connect(&m_animation, &QVariantAnimation::valueChanged, this, [this](const QVariant &v) {
            m_progress = v.toReal();
            if (reduced()) { hide(); m_animation.stop(); deleteLater(); }
            else update();
        });
        connect(&m_animation, &QVariantAnimation::finished, this, [this] {
            hide(); deleteLater();
        });
    }
    void start(int direction = 1) {
        m_direction = direction;
        if (reduced()) { deleteLater(); return; }
        setGeometry(parentWidget()->rect());
        raise(); show(); m_animation.start();
    }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        if (!m_outgoing.isNull()) {
            p.setOpacity(1.0-m_progress);
            p.drawPixmap(QRectF(-m_direction*18*m_progress,0,width(),height()), m_outgoing,
                         QRectF(m_outgoing.rect()));
        } else {
            p.setPen(Qt::NoPen);
            auto accent = palette().color(QPalette::Highlight);
            accent.setAlphaF(0.22*(1.0-m_progress));
            p.setBrush(accent);
            p.drawRoundedRect(QRectF(rect()).adjusted(1,1,-1,-1), 8,8);
        }
    }
private:
    QPixmap m_outgoing;
    QVariantAnimation m_animation;
    qreal m_progress{0};
    int m_direction{1};
};

inline void cancel(QWidget *root) {
    if (!root) return;
    for (auto *child : root->findChildren<QWidget *>("MotionOverlay")) {
        child->hide();
        child->deleteLater();
    }
}

inline void attachFeedback(QWidget *root) {
    for (auto *button : root->findChildren<QAbstractButton *>()) {
        QObject::connect(button, &QAbstractButton::pressed, button, [button] {
            if (reduced() || !button->isVisible()) return;
            for (auto *old : button->findChildren<QWidget *>("MotionOverlay", Qt::FindDirectChildrenOnly)) {
                old->hide(); old->deleteLater();
            }
            (new Overlay(button))->start();
        });
    }
}

class Stack final : public QStackedWidget {
public:
    using QStackedWidget::QStackedWidget;
    void switchTo(int index) {
        if (index < 0 || index >= count() || index == currentIndex()) return;
        cancelTransition();
        const auto old = currentWidget();
        const int direction = index > currentIndex() ? 1 : -1;
        QPixmap snapshot;
        // Avoid large offscreen allocations and unnecessary rendering while hidden.
        const qreal dpr = devicePixelRatioF();
        if (!reduced() && isVisible() && old && old->isVisible()
            && qreal(width())*height()*dpr*dpr <= 6000000)
            snapshot = old->grab();
        setCurrentIndex(index);
        if (!snapshot.isNull()) {
            m_overlay = new Overlay(this, std::move(snapshot));
            m_overlay->start(direction);
        }
    }
    void cancelTransition() {
        if (m_overlay) {
            m_overlay->hide();
            m_overlay->deleteLater();
            m_overlay.clear();
        }
    }
protected:
    void resizeEvent(QResizeEvent *event) override {
        cancelTransition();
        QStackedWidget::resizeEvent(event);
    }
    void hideEvent(QHideEvent *event) override {
        cancelTransition();
        QStackedWidget::hideEvent(event);
    }
private:
    QPointer<Overlay> m_overlay;
};
}
