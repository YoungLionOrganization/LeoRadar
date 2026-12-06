#pragma once
#include <QtGlobal>
#include <QSettings>

enum class TopologyStyle { Classic=0, RadarPulse=1, NeuralMesh=2, AuroraDepth=3 };
enum class TopologyRenderer { Automatic=0, Cpu=1, OpenGL=2 };

struct TopologyVisualOptions {
    TopologyStyle style{TopologyStyle::RadarPulse};
    TopologyRenderer renderer{TopologyRenderer::Automatic};
    bool orbit{true};
    bool particles{true};
    bool glow{true};
    bool animatedLinks{true};
    bool adaptive{true};
    int speed{100};
    int intensity{70};
    int fps{0}; // 0 = screen-aware automatic
    static TopologyVisualOptions load() {
        QSettings s; TopologyVisualOptions v;
        v.style=TopologyStyle(s.value("topology/style",0).toInt());
        v.renderer=TopologyRenderer(s.value("topology/renderer",0).toInt());
        v.orbit=s.value("topology/orbit",true).toBool();
        v.particles=s.value("topology/particles",true).toBool();
        v.glow=s.value("topology/glow",true).toBool();
        v.animatedLinks=s.value("topology/animatedLinks",true).toBool();
        v.adaptive=s.value("topology/adaptive",true).toBool();
        v.speed=s.value("topology/speed",100).toInt();
        v.intensity=s.value("topology/intensity",70).toInt();
        v.fps=s.value("topology/fps",0).toInt();
        // The previous default was indistinguishable from an explicit 60 FPS choice.
        // Migrate it to automatic once; new manual choices remain intact.
        if (!s.value("topology/fpsPolicyV2",false).toBool() && v.fps==60) v.fps=0;
        v.normalize();return v;
    }
    void save() const {
        QSettings s;s.setValue("topology/style",int(style));
        s.setValue("topology/renderer",int(renderer));
        s.setValue("topology/orbit",orbit);s.setValue("topology/particles",particles);
        s.setValue("topology/glow",glow);s.setValue("topology/animatedLinks",animatedLinks);
        s.setValue("topology/adaptive",adaptive);s.setValue("topology/speed",speed);
        s.setValue("topology/intensity",intensity);s.setValue("topology/fps",fps);
        s.setValue("topology/fpsPolicyV2",true);
    }
    void normalize() {
        if (int(style)<0 || int(style)>3) style=TopologyStyle::Classic;
        if (int(renderer)<0 || int(renderer)>2) renderer=TopologyRenderer::Automatic;
        speed=qBound(25,speed,200);
        intensity=qBound(0,intensity,100);
        if (fps!=0 && (fps<24 || fps>240)) fps=0;
    }
};
