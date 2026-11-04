#include "SCAnimation.h"

#include <QGraphicsOpacityEffect>

static QGraphicsOpacityEffect* ensureOpacityEffect(QWidget* w)
{
    auto* eff = qobject_cast<QGraphicsOpacityEffect*>(w->graphicsEffect());
    if (!eff) {
        eff = new QGraphicsOpacityEffect(w);
        eff->setOpacity(1.0);
        w->setGraphicsEffect(eff);
    }
    return eff;
}

QPropertyAnimation* SCAnimation::fadeIn(QWidget* target, int ms, QEasingCurve easing)
{
    if (!target) return nullptr;
    auto* eff = ensureOpacityEffect(target);
    eff->setOpacity(0.0);

    auto* anim = new QPropertyAnimation(eff, "opacity", target);
    anim->setDuration(ms);
    anim->setStartValue(0.0);
    anim->setEndValue(1.0);
    anim->setEasingCurve(easing);
    anim->start(QAbstractAnimation::DeleteWhenStopped);
    return anim;
}

QPropertyAnimation* SCAnimation::fadeOut(QWidget* target, int ms, QEasingCurve easing)
{
    if (!target) return nullptr;
    auto* eff = ensureOpacityEffect(target);

    auto* anim = new QPropertyAnimation(eff, "opacity", target);
    anim->setDuration(ms);
    anim->setStartValue(eff->opacity());
    anim->setEndValue(0.0);
    anim->setEasingCurve(easing);
    anim->start(QAbstractAnimation::DeleteWhenStopped);
    return anim;
}

QPropertyAnimation* SCAnimation::scaleTo(QWidget* target, double scale, int ms, QEasingCurve easing)
{
    if (!target) return nullptr;
    auto* anim = new QPropertyAnimation(target, "geometry", target);
    // 以当前 geometry 中心缩放
    QRect r = target->geometry();
    QPoint c = r.center();
    int w = static_cast<int>(r.width() * scale);
    int h = static_cast<int>(r.height() * scale);
    QRect targetRect(c.x() - w / 2, c.y() - h / 2, w, h);

    anim->setDuration(ms);
    anim->setStartValue(r);
    anim->setEndValue(targetRect);
    anim->setEasingCurve(easing);
    anim->start(QAbstractAnimation::DeleteWhenStopped);
    return anim;
}

QPropertyAnimation* SCAnimation::slideUp(QWidget* target, int distance, int ms, QEasingCurve easing)
{
    if (!target) return nullptr;
    auto* anim = new QPropertyAnimation(target, "pos", target);
    QPoint start = target->pos();
    QPoint end = start - QPoint(0, distance);
    anim->setDuration(ms);
    anim->setStartValue(start);
    anim->setEndValue(end);
    anim->setEasingCurve(easing);
    anim->start(QAbstractAnimation::DeleteWhenStopped);
    return anim;
}

QPropertyAnimation* SCAnimation::slideDown(QWidget* target, int distance, int ms, QEasingCurve easing)
{
    if (!target) return nullptr;
    auto* anim = new QPropertyAnimation(target, "pos", target);
    QPoint start = target->pos();
    QPoint end = start + QPoint(0, distance);
    anim->setDuration(ms);
    anim->setStartValue(start);
    anim->setEndValue(end);
    anim->setEasingCurve(easing);
    anim->start(QAbstractAnimation::DeleteWhenStopped);
    return anim;
}

QPropertyAnimation* SCAnimation::springBounce(QWidget* target, double amplitude, int ms)
{
    if (!target) return nullptr;
    auto* anim = new QPropertyAnimation(target, "geometry", target);
    QRect r = target->geometry();
    QPoint c = r.center();
    int w = static_cast<int>(r.width() * amplitude);
    int h = static_cast<int>(r.height() * amplitude);
    QRect peak(c.x() - w / 2, c.y() - h / 2, w, h);

    anim->setDuration(ms);
    anim->setKeyValueAt(0.0, r);
    anim->setKeyValueAt(0.4, peak);
    anim->setKeyValueAt(1.0, r);
    anim->setEasingCurve(QEasingCurve::OutElastic);
    anim->start(QAbstractAnimation::DeleteWhenStopped);
    return anim;
}
