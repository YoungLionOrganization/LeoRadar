#pragma once
#include <QtGlobal>

enum class TopologyStyle { Classic=0, RadarPulse=1, NeuralMesh=2, AuroraDepth=3 };

struct TopologyVisualOptions {
    TopologyStyle style{TopologyStyle::RadarPulse};
    bool orbit{true};
    bool particles{true};
    bool glow{true};
    bool animatedLinks{true};
    bool adaptive{true};
    int speed{100};
    int intensity{70};
    int fps{60};
    void normalize() {
        if (int(style)<0 || int(style)>3) style=TopologyStyle::Classic;
        speed=qBound(25,speed,200);
        intensity=qBound(0,intensity,100);
        if (fps!=30 && fps!=60 && fps!=120 && fps!=144) fps=60;
    }
};
