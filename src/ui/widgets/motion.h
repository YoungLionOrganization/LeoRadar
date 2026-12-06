#pragma once

#include <QApplication>
#include <QStackedWidget>
#include <QPointer>
#include <QPainter>
#include <QPixmap>
#include <QVariantAnimation>
#include <QResizeEvent>
#include <QHideEvent>
#include <QShowEvent>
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

inline void flash(QWidget *widget) {
    if (!widget || reduced() || !widget->isVisible()) return;
    // Coalesce high-frequency updates instead of restarting animations on every observation.
    for (auto *old : widget->findChildren<QWidget *>("MotionOverlay", Qt::FindDirectChildrenOnly))
        if (old->isVisible()) return;
    (new Overlay(widget))->start();
}

inline void attachFeedback(QWidget *root) {
    for (auto *button : root->findChildren<QAbstractButton *>()) {
        QObject::connect(button, &QAbstractButton::pressed, button, [button] {
            flash(button);
        });
    }
}

// Thin, layout-stable progress track: real fraction or explicitly indeterminate.
// Hidden pages never run an animation; text remains authoritative.
class ProgressStrip final : public QWidget {
public:
    explicit ProgressStrip(QWidget *parent=nullptr) : QWidget(parent) {
        setObjectName("WorkspaceProgressStrip");
        setFixedHeight(5);
        connect(&m_animation,&QVariantAnimation::valueChanged,this,[this](const QVariant &value) {
            m_display=value.toReal(); update();
        });
    }
    void setProgress(qreal fraction, bool busy) {
        fraction=qBound(qreal(0),fraction,qreal(1));
        if (qAbs(m_target-fraction)<0.0001 && m_busy==busy) return;
        m_target=fraction;
        m_busy=busy;
        restart();
    }
    void refreshMotion() { restart(); }
    qreal targetFraction() const { return m_target; }
    bool indeterminate() const { return m_busy; }
protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this); p.setRenderHint(QPainter::Antialiasing);
        const QRectF track(rect());
        p.setPen(Qt::NoPen);
        p.setBrush(palette().color(QPalette::Mid));
        p.drawRoundedRect(track,2.5,2.5);
        p.setBrush(palette().color(QPalette::Highlight));
        if (m_busy) {
            const qreal widthPart=track.width()*0.24;
            const qreal x=reduced()?0:(track.width()-widthPart)*m_display;
            p.drawRoundedRect(QRectF(x,0,widthPart,track.height()),2.5,2.5);
        } else if (m_display>0) {
            p.drawRoundedRect(QRectF(0,0,track.width()*m_display,track.height()),2.5,2.5);
        }
    }
    void showEvent(QShowEvent *event) override { QWidget::showEvent(event); restart(); }
    void hideEvent(QHideEvent *event) override { m_animation.stop(); m_display=m_target; QWidget::hideEvent(event); }
private:
    void restart() {
        m_animation.stop();
        if (!isVisible() || reduced()) {m_display=m_busy?0:m_target;update();return;}
        m_animation.setLoopCount(m_busy?-1:1);
        m_animation.setDuration(m_busy?1100:180);
        m_animation.setEasingCurve(m_busy?QEasingCurve::InOutSine:QEasingCurve::OutCubic);
        m_animation.setStartValue(m_busy?0.0:m_display);
        m_animation.setEndValue(m_busy?1.0:m_target);
        m_animation.start();
    }
    QVariantAnimation m_animation;
    qreal m_target{0};
    qreal m_display{0};
    bool m_busy{false};
};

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
