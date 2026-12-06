#include "../../src/ui/widgets/motion.h"
#include <QLabel>
#include <QtTest>

class MotionTests final : public QObject {
    Q_OBJECT
private slots:
    void switchIsImmediateAndOverlayDoesNotConsumeInput() {
        Motion::Stack stack;
        stack.addWidget(new QLabel("First"));
        stack.addWidget(new QLabel("Second"));
        stack.resize(360,240); stack.show();
        QCoreApplication::processEvents();
        qApp->setProperty("leoradarReduceMotion",false);
        stack.switchTo(1);
        QCOMPARE(stack.currentIndex(),1);
        auto *overlay=stack.findChild<QWidget *>("MotionOverlay");
        QVERIFY(overlay);
        QVERIFY(overlay->testAttribute(Qt::WA_TransparentForMouseEvents));
        stack.switchTo(0);
        QCOMPARE(stack.currentIndex(),0);
        QTRY_VERIFY(stack.findChildren<QWidget *>("MotionOverlay").isEmpty());
    }
    void coalescesRepeatedFeedback() {
        QWidget target;
        target.resize(200,80);
        target.show();
        qApp->setProperty("leoradarReduceMotion",false);
        Motion::flash(&target);
        Motion::flash(&target);
        QCOMPARE(target.findChildren<QWidget *>("MotionOverlay").size(),1);
        QTRY_VERIFY(target.findChildren<QWidget *>("MotionOverlay").isEmpty());
    }
    void reducedMotionSkipsTransition() {
        Motion::Stack stack;
        stack.addWidget(new QLabel("First"));
        stack.addWidget(new QLabel("Second"));
        stack.show();
        qApp->setProperty("leoradarReduceMotion",true);
        stack.switchTo(1);
        QCOMPARE(stack.currentIndex(),1);
        QVERIFY(stack.findChildren<QWidget *>("MotionOverlay").isEmpty());
        qApp->setProperty("leoradarReduceMotion",false);
    }
};
QTEST_MAIN(MotionTests)
#include "test_motion.moc"
