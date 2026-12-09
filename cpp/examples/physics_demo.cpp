#include "b2d/physics/physics_system.hpp"

#include <cstdio>

namespace {

void drawResult(const char* label, const b2d::Manifold& manifold) {
  std::printf("%-22s colliding=%d depth=%.2f normal=(%.2f,%.2f)\n", label, static_cast<int>(manifold.colliding),
              static_cast<double>(manifold.depth), static_cast<double>(manifold.normal.x), static_cast<double>(manifold.normal.y));
}

}

int main() {
  const b2d::Manifold aabb = b2d::collideAabb(b2d::Aabb::fromCenterSize(b2d::Vec2{0, 0}, b2d::Vec2{32, 32}),
                                              b2d::Aabb::fromCenterSize(b2d::Vec2{20, 0}, b2d::Vec2{32, 32}));
  drawResult("AABB vs AABB", aabb);

  const b2d::Manifold circles = b2d::collideCircleCircle(b2d::Vec2{0, 0}, b2d::Scalar{10}, b2d::Vec2{15, 0}, b2d::Scalar{10});
  drawResult("circle vs circle", circles);

  const b2d::ColliderShape triangle = b2d::ColliderShape::triangle(b2d::Scalar{32});
  const b2d::ColliderShape hexagon = b2d::ColliderShape::regularPolygon(6, b2d::Scalar{16});
  const b2d::Manifold polygons = b2d::collideShapes(triangle, b2d::Vec2{0, 0}, b2d::Scalar{0}, hexagon, b2d::Vec2{12, 0}, b2d::Scalar{0.3f});
  drawResult("triangle vs hexagon", polygons);
  std::printf("%-22s points=%zu area=%.1f convex=%d\n", "polygon data", triangle.points.size(),
              static_cast<double>(hexagon.area()), static_cast<int>(hexagon.convex()));

  b2d::PhysicsSystem physics;
  physics.setGravity(b2d::Vec2{0, 600});

  int collisions = 0;
  int triggers = 0;
  physics.setCollisionHandler([&collisions](const b2d::PhysicsEvent&) { ++collisions; });
  physics.setTriggerHandler([&triggers](const b2d::TriggerEvent&) { ++triggers; });

  (void)physics.createStatic(b2d::ColliderShape::box(640, 32), b2d::Vec2{320, 400});
  const std::uint32_t player = physics.createDynamic(b2d::ColliderShape::box(32, 48), b2d::Vec2{100, 100}, b2d::Scalar{2});
  const std::uint32_t coin = physics.createTrigger(b2d::ColliderShape::circle(16), b2d::Vec2{180, 340});
  (void)coin;
  physics.body(player)->setLayer(b2d::collisionLayer(1), 0xffffffffu);
  physics.body(player)->setFriction(b2d::Scalar{0.4f});

  for (int frame = 0; frame < 180; ++frame) {
    if (frame == 30) physics.body(player)->setVelocity(b2d::Vec2{180, 0});
    physics.step(b2d::Scalar{1} / b2d::Scalar{60});
  }
  std::printf("simulated            frames=180 player=(%.1f,%.1f) velocity=(%.1f,%.1f)\n", static_cast<double>(physics.body(player)->position().x),
              static_cast<double>(physics.body(player)->position().y), static_cast<double>(physics.body(player)->velocity().x),
              static_cast<double>(physics.body(player)->velocity().y));
  std::printf("%-22s contacts=%d triggers=%d grounded=%d\n", "events", collisions, triggers, static_cast<int>(physics.grounded(player)));

  const b2d::RaycastResult hit = physics.raycast(b2d::Vec2{0, 400}, b2d::Vec2{1, 0}, b2d::Scalar{1000});
  std::printf("%-22s hit=%d body=%u distance=%.1f point=(%.1f,%.1f)\n", "raycast floor", static_cast<int>(hit.hit), hit.body,
              static_cast<double>(hit.distance), static_cast<double>(hit.point.x), static_cast<double>(hit.point.y));

  const b2d::ShapeCastResult cast = physics.circleCast(b2d::Vec2{100, 100}, b2d::Scalar{8}, b2d::Vec2{0, 1}, b2d::Scalar{1000});
  std::printf("%-22s hit=%d distance=%.1f\n", "circle cast down", static_cast<int>(cast.hit), static_cast<double>(cast.distance));

  const std::vector<std::uint32_t> nearby = physics.queryCircle(b2d::Vec2{100, 100}, b2d::Scalar{120});
  std::printf("%-22s bodies=%zu\n", "query circle", nearby.size());

  std::printf("%-22s bodies=%zu colliders=%zu\n", "world stats", physics.bodyCount(), physics.colliderCount());
  return 0;
}
