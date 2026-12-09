#include "b2d/render/lighting.hpp"
#include <cstdio>
int main(){
  b2d::LightSystem lights; b2d::LightmapConfig c; c.width=32;c.height=32;c.ambient=b2d::Color::black();
  lights.configure(c); lights.setViewport(b2d::Aabb{b2d::Vec2{0,0},b2d::Vec2{320,320}});
  lights.addLight(b2d::Light::point(b2d::Vec2{160,160}, b2d::Scalar{120}, b2d::Color::white(), b2d::Scalar{1}));
  const b2d::Lightmap& m = lights.bake();
  b2d::Color p = m.sample(b2d::Scalar{0.5f}, b2d::Scalar{0.5f});
  std::printf("w=%d h=%d r=%.3f lit=%zu active=%zu\n", m.width(), m.height(), p.r, lights.stats().litPixels, lights.stats().activeLights);
  std::printf("at(16,16)=%.3f\n", m.at(16,16).r);
}
