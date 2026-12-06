#pragma once
#include <QtGlobal>
#include <cmath>
#include <algorithm>

// Pure policy: screen refresh is a ceiling, not a promise of measured FPS.
// Keep a conservative starting rate, with hysteresis for GUI/paint load.
class TopologyFramePacer {
public:
    static int ceiling(double refresh, int manual, bool detailed) {
        if (!std::isfinite(refresh) || refresh<20 || refresh>1000) refresh=60;
        const int screen=qBound(20,qRound(refresh),240);
        return qMin(detailed?screen:10,manual>0?manual:240);
    }
    static int interval(int fps) { return qMax(1,int(std::ceil(1000.0/qMax(1,fps)))); }
    int target() const { return m_target; }
    void configure(int cap,bool adapt) {
        cap=qBound(10,cap,240);
        if (cap==m_cap && adapt==m_adapt) return;
        m_cap=cap;m_adapt=adapt;m_good=0;m_bad=0;
        m_target=adapt?qMin(cap,60):cap;
    }
    void reset() {m_good=0;m_bad=0;m_target=m_adapt?qMin(m_cap,60):m_cap;}
    void sample(double costMs,double cadenceMs,bool painted) {
        if (!m_adapt || !painted || !std::isfinite(costMs) || !std::isfinite(cadenceMs)) return;
        const double budget=interval(m_target);
        if (costMs>budget*0.65 || cadenceMs>budget*1.30) {
            m_good=0;
            if (++m_bad>=2) {m_bad=0;m_target=lower(m_target);}
        } else if (costMs<budget*0.35 && cadenceMs<budget*1.12) {
            m_bad=0;
            if (++m_good>=3) {m_good=0;m_target=higher(m_target);}
        } else {m_good=0;m_bad=0;}
    }
private:
    int lower(int current) const {
        for(int level:{200,165,144,120,90,75,60,45,30,24,15,10})
            if(level<current)return qMin(level,m_cap);
        return qMin(current,m_cap);
    }
    int higher(int current) const {
        for(int level:{15,24,30,45,60,75,90,120,144,165,200,240})
            if(level>current)return qMin(level,m_cap);
        return m_cap;
    }
    int m_cap{60},m_target{60},m_good{0},m_bad{0};
    bool m_adapt{true};
};
