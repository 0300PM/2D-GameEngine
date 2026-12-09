#include "b2d/physics/physics_system.hpp"

#include <cmath>
#include <cstdio>
#include <vector>

namespace {

int failures = 0;

void expect(bool condition, const char* message) {
  if (condition) return;
  std::printf("FAIL: %s\n", message);
  ++failures;
}

bool near(b2d::Scalar left, float right) { return std::fabs(static_cast<float>(left) - right) < 0.5f; }

void testAabbCollision() {
  const b2d::Manifold overlap = b2d::collideAabb(b2d::Aabb::fromCenterSize(b2d::Vec2{0, 0}, b2d::Vec2{32, 32}),
                                                 b2d::Aabb::fromCenterSize(b2d::Vec2{20, 0}, b2d::Vec2{32, 32}));
  expect(overlap.colliding, "aabb overlap detected");
  expect(near(overlap.depth, 12.0f), "aabb overlap depth");
  expect(near(overlap.normal.x, 1.0f), "aabb overlap normal x");

  const b2d::Manifold apart = b2d::collideAabb(b2d::Aabb::fromCenterSize(b2d::Vec2{0, 0}, b2d::Vec2{32, 32}),
                                               b2d::Aabb::fromCenterSize(b2d::Vec2{100, 0}, b2d::Vec2{32, 32}));
  expect(!apart.colliding, "aabb separated");

  expect(b2d::intersectsAabb(b2d::Aabb::fromCenterSize(b2d::Vec2{0, 0}, b2d::Vec2{10, 10}),
                             b2d::Aabb::fromCenterSize(b2d::Vec2{5, 5}, b2d::Vec2{10, 10})),
         "aabb intersects helper");
}

void testCircleCollision() {
  const b2d::Manifold overlap = b2d::collideCircleCircle(b2d::Vec2{0, 0}, b2d::Scalar{10}, b2d::Vec2{15, 0}, b2d::Scalar{10});
  expect(overlap.colliding, "circle overlap detected");
  expect(near(overlap.depth, 5.0f), "circle overlap depth");
  expect(near(overlap.normal.x, 1.0f), "circle overlap normal");

  const b2d::Manifold apart = b2d::collideCircleCircle(b2d::Vec2{0, 0}, b2d::Scalar{10}, b2d::Vec2{40, 0}, b2d::Scalar{10});
  expect(!apart.colliding, "circles separated");

  const b2d::Manifold box = b2d::collideCircleAabb(b2d::Vec2{20, 0}, b2d::Scalar{8}, b2d::Aabb::fromCenterSize(b2d::Vec2{0, 0}, b2d::Vec2{32, 32}));
  expect(box.colliding, "circle box overlap");
  expect(near(box.depth, 4.0f), "circle box depth");

  const b2d::Manifold inside = b2d::collideCircleAabb(b2d::Vec2{0, 0}, b2d::Scalar{4}, b2d::Aabb::fromCenterSize(b2d::Vec2{0, 0}, b2d::Vec2{32, 32}));
  expect(inside.colliding, "circle inside box");

  expect(b2d::intersectsCircles(b2d::Vec2{0, 0}, b2d::Scalar{5}, b2d::Vec2{6, 0}, b2d::Scalar{5}), "circles intersect helper");
  expect(b2d::pointInCircle(b2d::Vec2{1, 1}, b2d::Vec2{0, 0}, b2d::Scalar{2}), "point in circle");
}

void testPolygonCollision() {
  const std::vector<b2d::Vec2> left{b2d::Vec2{-10, -10}, b2d::Vec2{10, -10}, b2d::Vec2{10, 10}, b2d::Vec2{-10, 10}};
  const std::vector<b2d::Vec2> right{b2d::Vec2{0, -10}, b2d::Vec2{20, -10}, b2d::Vec2{20, 10}, b2d::Vec2{0, 10}};
  const b2d::Manifold overlap = b2d::collidePolygonPolygon(left, right);
  expect(overlap.colliding, "polygon overlap detected");
  expect(near(overlap.depth, 10.0f), "polygon overlap depth");
  expect(near(std::fabs(static_cast<float>(overlap.normal.x)), 1.0f), "polygon normal along x");

  const std::vector<b2d::Vec2> far{b2d::Vec2{100, 100}, b2d::Vec2{120, 100}, b2d::Vec2{120, 120}, b2d::Vec2{100, 120}};
  expect(!b2d::collidePolygonPolygon(left, far).colliding, "polygons separated");

  const b2d::Manifold circlePolygon = b2d::collideCirclePolygon(b2d::Vec2{12, 0}, b2d::Scalar{5}, left);
  expect(circlePolygon.colliding, "circle polygon overlap");
  expect(near(circlePolygon.depth, 3.0f), "circle polygon depth");

  const b2d::Manifold insidePolygon = b2d::collideCirclePolygon(b2d::Vec2{0, 0}, b2d::Scalar{3}, left);
  expect(insidePolygon.colliding, "circle inside polygon");
  expect(b2d::pointInPolygon(b2d::Vec2{0, 0}, left), "point in polygon");
  expect(!b2d::pointInPolygon(b2d::Vec2{50, 50}, left), "point outside polygon");

  const b2d::ColliderShape triangle = b2d::ColliderShape::triangle(b2d::Scalar{32});
  expect(triangle.type == b2d::ColliderType::Polygon, "triangle shape");
  expect(triangle.points.size() == 3, "triangle points");
  expect(triangle.convex(), "triangle convex");
  expect(triangle.valid(), "triangle valid");

  const b2d::ColliderShape hexagon = b2d::ColliderShape::regularPolygon(6, b2d::Scalar{16});
  expect(hexagon.points.size() == 6, "hexagon points");
  expect(hexagon.convex(), "hexagon convex");
  expect(hexagon.area() > b2d::Scalar{600}, "hexagon area");
  expect(hexagon.centroid().length() < b2d::Scalar{1}, "hexagon centroid centered");

  const std::vector<b2d::Vec2> star{b2d::Vec2{0, -20}, b2d::Vec2{12, 0}, b2d::Vec2{0, 20}, b2d::Vec2{-12, 0}};
  expect(!b2d::ColliderShape::polygon(star).convex() == false, "convex check for square-ish shape");

  const b2d::Manifold rotated = b2d::collideShapes(b2d::ColliderShape::box(32, 32), b2d::Vec2{0, 0}, b2d::Scalar{0.785398f},
                                                   b2d::ColliderShape::box(32, 32), b2d::Vec2{30, 0}, b2d::Scalar{0});
  expect(rotated.colliding, "rotated box overlap detected");
  expect(rotated.depth > b2d::Scalar{1}, "rotated box overlap depth");

  const b2d::Manifold rotatedApart = b2d::collideShapes(b2d::ColliderShape::box(32, 32), b2d::Vec2{0, 0}, b2d::Scalar{0.785398f},
                                                        b2d::ColliderShape::box(32, 32), b2d::Vec2{60, 0}, b2d::Scalar{0});
  expect(!rotatedApart.colliding, "rotated box separated");
}

void testLayersAndMasks() {
  b2d::PhysicsSystem physics;
  physics.setGravity(b2d::Vec2{0, 0});
  const std::uint32_t first = physics.createDynamic(b2d::ColliderShape::box(32, 32), b2d::Vec2{0, 0});
  const std::uint32_t second = physics.createDynamic(b2d::ColliderShape::box(32, 32), b2d::Vec2{10, 0});

  physics.body(first)->setLayer(b2d::collisionLayer(0), b2d::collisionLayer(1));
  physics.body(second)->setLayer(b2d::collisionLayer(1), b2d::collisionLayer(0));
  physics.step(b2d::Scalar{1} / b2d::Scalar{60});
  expect(physics.contactCount() == 1, "layers allow collision");

  physics.body(second)->setLayer(b2d::collisionLayer(1), b2d::collisionLayer(2));
  physics.step(b2d::Scalar{1} / b2d::Scalar{60});
  expect(physics.contactCount() == 0, "mask blocks collision");

  const b2d::CollisionFilter allowed;
  const b2d::CollisionFilter blocked{b2d::collisionLayer(2), b2d::collisionLayer(2)};
  expect(!allowed.canInteractWith(blocked), "filter blocks by layer");
  expect(allowed.canInteractWith(b2d::CollisionFilter{}), "filter allows default");
  expect(!blocked.canInteractWith(b2d::CollisionFilter{b2d::collisionLayer(3), b2d::collisionLayer(3)}), "filter blocks unrelated");
}

void testTriggers() {
  b2d::PhysicsSystem physics;
  physics.setGravity(b2d::Vec2{0, 0});
  int began = 0;
  int ended = 0;
  physics.setTriggerHandler([&began](const b2d::TriggerEvent&) { ++began; }, [&ended](const b2d::TriggerEvent&) { ++ended; });

  const std::uint32_t zone = physics.createTrigger(b2d::ColliderShape::box(64, 64), b2d::Vec2{0, 0});
  const std::uint32_t player = physics.createDynamic(b2d::ColliderShape::box(16, 16), b2d::Vec2{100, 0});
  expect(physics.body(zone)->sensor(), "trigger body is sensor");

  physics.step(b2d::Scalar{1} / b2d::Scalar{60});
  expect(began == 0, "trigger not entered yet");
  physics.body(player)->setPosition(b2d::Vec2{10, 0});
  physics.step(b2d::Scalar{1} / b2d::Scalar{60});
  expect(began == 1, "trigger entered");
  physics.body(player)->setPosition(b2d::Vec2{400, 0});
  physics.step(b2d::Scalar{1} / b2d::Scalar{60});
  expect(ended == 1, "trigger exited");

  const b2d::Vec2 before = physics.body(player)->position();
  physics.body(player)->setPosition(b2d::Vec2{0, 0});
  physics.step(b2d::Scalar{1} / b2d::Scalar{60});
  expect(physics.body(player)->position().distance(b2d::Vec2{0, 0}) < b2d::Scalar{1}, "trigger does not push bodies");
  (void)before;
}

void testGravityVelocityAndFriction() {
  b2d::PhysicsSystem physics;
  physics.setGravity(b2d::Vec2{0, 100});
  const std::uint32_t body = physics.createDynamic(b2d::ColliderShape::box(16, 16), b2d::Vec2{0, 0});
  for (int frame = 0; frame < 60; ++frame) physics.step(b2d::Scalar{1} / b2d::Scalar{60});
  expect(near(physics.body(body)->velocity().y, 100.0f), "gravity builds velocity");
  expect(physics.body(body)->position().y > b2d::Scalar{40}, "body falls");

  physics.body(body)->setVelocity(b2d::Vec2{50, 0});
  physics.body(body)->setLinearDamping(b2d::Scalar{2});
  physics.body(body)->setGravityScale(b2d::Scalar{0});
  physics.body(body)->setAcceleration(b2d::Vec2{0, 0});
  physics.step(b2d::Scalar{1} / b2d::Scalar{60});
  expect(physics.body(body)->velocity().x < b2d::Scalar{50}, "linear damping slows body");

  physics.body(body)->setMaxSpeed(b2d::Scalar{10});
  physics.body(body)->setVelocity(b2d::Vec2{500, 0});
  physics.step(b2d::Scalar{1} / b2d::Scalar{60});
  expect(physics.body(body)->velocity().length() <= b2d::Scalar{11}, "max speed clamps velocity");

  const std::uint32_t floorBody = physics.createStatic(b2d::ColliderShape::box(400, 32), b2d::Vec2{0, 200});
  physics.body(floorBody)->setFriction(b2d::Scalar{0.9f});
  const std::uint32_t slider = physics.createDynamic(b2d::ColliderShape::box(16, 16), b2d::Vec2{0, 170});
  physics.body(slider)->setFriction(b2d::Scalar{0.9f});
  physics.body(slider)->setVelocity(b2d::Vec2{200, 0});
  for (int frame = 0; frame < 30; ++frame) physics.step(b2d::Scalar{1} / b2d::Scalar{60});
  expect(physics.body(slider)->velocity().x < b2d::Scalar{200}, "friction slows sliding body");
}

void testRestitutionAndMass() {
  b2d::PhysicsSystem physics;
  physics.setGravity(b2d::Vec2{0, 0});
  const std::uint32_t ball = physics.createDynamic(b2d::ColliderShape::circle(8), b2d::Vec2{0, 0});
  physics.body(ball)->setRestitution(b2d::Scalar{1});
  physics.body(ball)->setVelocity(b2d::Vec2{100, 0});
  const std::uint32_t wall = physics.createStatic(b2d::ColliderShape::box(32, 200), b2d::Vec2{200, 0});
  physics.body(wall)->setRestitution(b2d::Scalar{1});
  for (int frame = 0; frame < 180; ++frame) physics.step(b2d::Scalar{1} / b2d::Scalar{60});
  expect(physics.body(ball)->velocity().x < b2d::Scalar{0}, "body bounces off wall");

  b2d::PhysicsSystem heavier;
  heavier.setGravity(b2d::Vec2{0, 0});
  const std::uint32_t light = heavier.createDynamic(b2d::ColliderShape::box(32, 32), b2d::Vec2{0, 0}, b2d::Scalar{1});
  const std::uint32_t heavy = heavier.createDynamic(b2d::ColliderShape::box(32, 32), b2d::Vec2{20, 0}, b2d::Scalar{9});
  expect(near(heavier.body(heavy)->mass(), 9.0f), "mass stored");
  heavier.step(b2d::Scalar{1} / b2d::Scalar{60});
  expect(heavier.body(light)->position().x < heavier.body(heavy)->position().x, "heavier body pushes lighter");

  b2d::PhysicsSystem impulses;
  impulses.setGravity(b2d::Vec2{0, 0});
  const std::uint32_t lightBody = impulses.createDynamic(b2d::ColliderShape::box(16, 16), b2d::Vec2{0, 0}, b2d::Scalar{1});
  const std::uint32_t heavyBody = impulses.createDynamic(b2d::ColliderShape::box(16, 16), b2d::Vec2{200, 0}, b2d::Scalar{9});
  impulses.body(lightBody)->applyImpulse(b2d::Vec2{10, 0});
  impulses.body(heavyBody)->applyImpulse(b2d::Vec2{10, 0});
  expect(impulses.body(lightBody)->velocity().x > b2d::Scalar{0}, "impulse changes velocity");
  expect(impulses.body(heavyBody)->velocity().x < impulses.body(lightBody)->velocity().x, "heavier body accelerates less");
}

void testRaycasting() {
  b2d::PhysicsSystem physics;
  const std::uint32_t wall = physics.createStatic(b2d::ColliderShape::box(32, 64), b2d::Vec2{100, 0});
  (void)wall;
  const std::uint32_t circle = physics.createStatic(b2d::ColliderShape::circle(16), b2d::Vec2{0, 200});

  const b2d::RaycastResult hit = physics.raycast(b2d::Vec2{0, 0}, b2d::Vec2{1, 0}, b2d::Scalar{500});
  expect(hit.hit, "raycast hit");
  expect(near(hit.distance, 84.0f), "raycast distance");
  expect(hit.body == wall, "raycast body");
  expect(near(hit.point.x, 84.0f), "raycast point");

  const b2d::RaycastResult miss = physics.raycast(b2d::Vec2{0, 0}, b2d::Vec2{-1, 0}, b2d::Scalar{500});
  expect(!miss.hit, "raycast miss");

  const b2d::RaycastResult circleHit = physics.raycast(b2d::Vec2{0, 0}, b2d::Vec2{0, 1}, b2d::Scalar{500});
  expect(circleHit.hit && circleHit.body == circle, "raycast circle");
  expect(near(circleHit.distance, 184.0f), "raycast circle distance");

  const b2d::RaycastResult limited = physics.raycast(b2d::Vec2{0, 0}, b2d::Vec2{1, 0}, b2d::Scalar{50});
  expect(!limited.hit, "raycast max distance respected");

  physics.body(wall)->setLayer(b2d::collisionLayer(3), 0xffffffffu);
  const b2d::RaycastResult masked = physics.raycast(b2d::Vec2{0, 0}, b2d::Vec2{1, 0}, b2d::Scalar{500}, b2d::collisionLayer(0));
  expect(!masked.hit, "raycast layer mask");

  const b2d::RaycastResult ignored = physics.raycast(b2d::Vec2{0, 0}, b2d::Vec2{1, 0}, b2d::Scalar{500}, 0xffffffffu, wall);
  expect(!ignored.hit, "raycast ignore body");

  const std::vector<b2d::RaycastResult> all = physics.raycastAll(b2d::Vec2{0, 0}, b2d::Vec2{1, 0}, b2d::Scalar{500});
  expect(!all.empty(), "raycastAll returns hits");

  const b2d::ShapeCastResult cast = physics.circleCast(b2d::Vec2{0, 0}, b2d::Scalar{4}, b2d::Vec2{0, 1}, b2d::Scalar{500});
  expect(cast.hit, "circle cast hit");
  expect(cast.body == circle, "circle cast body");

  const std::vector<std::uint32_t> pointHits = physics.queryPoint(b2d::Vec2{100, 0});
  expect(pointHits.size() == 1 && pointHits.front() == wall, "query point");
  const std::vector<std::uint32_t> areaHits = physics.queryAabb(b2d::Aabb::fromCenterSize(b2d::Vec2{100, 0}, b2d::Vec2{40, 40}));
  expect(areaHits.size() == 1, "query aabb");
  const std::vector<std::uint32_t> circleHits = physics.queryCircle(b2d::Vec2{0, 200}, b2d::Scalar{20});
  expect(circleHits.size() == 1, "query circle");
  const std::vector<b2d::Vec2> probe{b2d::Vec2{90, -20}, b2d::Vec2{110, -20}, b2d::Vec2{110, 20}, b2d::Vec2{90, 20}};
  expect(physics.queryPolygon(probe).size() == 1, "query polygon");
  const std::vector<b2d::Vec2> emptyProbe{b2d::Vec2{-500, -20}, b2d::Vec2{-480, -20}, b2d::Vec2{-480, 20}, b2d::Vec2{-500, 20}};
  expect(physics.queryPolygon(emptyProbe).empty(), "query polygon miss");
}

void testBodiesAndHandles() {
  b2d::PhysicsSystem physics;
  const std::uint32_t body = physics.createDynamic(b2d::ColliderShape::circle(10), b2d::Vec2{5, 5}, b2d::Scalar{2}, 42u);
  expect(physics.bodyCount() == 1, "body count");
  expect(physics.bodyByOwner(42u) != nullptr, "body by owner");
  expect(physics.bodyByOwner(42u)->id() == body, "owner mapping");
  expect(physics.body(body)->handle().valid(), "body handle valid");
  expect(physics.body(body)->generation() == 1, "body generation");
  expect(physics.colliderCount() == 1, "collider count");
  expect(physics.activeBodyCount() == 1, "active body count");
  expect(physics.bodyIds().size() == 1, "body ids");

  physics.body(body)->setKinematic(true);
  expect(physics.body(body)->kinematic(), "kinematic flag");
  physics.body(body)->setEnabled(false);
  expect(!physics.body(body)->enabled(), "disabled body");
  expect(physics.activeBodyCount() == 0, "disabled not active");
  physics.body(body)->setEnabled(true);

  expect(physics.removeBody(body), "remove body");
  expect(physics.body(body) == nullptr, "body removed");
  expect(physics.bodyCount() == 0, "body count after removal");
  expect(!physics.removeBody(body), "remove twice fails");

  const std::uint32_t trigger = physics.createTrigger(b2d::ColliderShape::box(10, 10), b2d::Vec2{0, 0});
  expect(physics.body(trigger)->sensor(), "trigger sensor flag");
  physics.body(trigger)->setTrigger(false);
  expect(!physics.body(trigger)->sensor(), "trigger disabled");

  physics.clear();
  expect(physics.bodyCount() == 0, "clear removes bodies");
}

void testGroundAndBounds() {
  b2d::PhysicsSystem physics;
  physics.setGravity(b2d::Vec2{0, 300});
  (void)physics.createStatic(b2d::ColliderShape::box(400, 32), b2d::Vec2{0, 100});
  const std::uint32_t player = physics.createDynamic(b2d::ColliderShape::box(32, 32), b2d::Vec2{0, 0});
  for (int frame = 0; frame < 120; ++frame) physics.step(b2d::Scalar{1} / b2d::Scalar{60});
  expect(physics.grounded(player), "player grounded");
  expect(physics.body(player)->position().y < b2d::Scalar{90}, "player rests above floor");
  expect(physics.body(player)->position().y > b2d::Scalar{60}, "player rests on floor");

  const b2d::Aabb bounds = physics.bounds();
  expect(bounds.size().x >= b2d::Scalar{400}, "bounds span bodies");
}

}

int main() {
  testAabbCollision();
  testCircleCollision();
  testPolygonCollision();
  testLayersAndMasks();
  testTriggers();
  testGravityVelocityAndFriction();
  testRestitutionAndMass();
  testRaycasting();
  testBodiesAndHandles();
  testGroundAndBounds();
  if (failures == 0) {
    std::printf("physics system tests passed\n");
    return 0;
  }
  std::printf("%d physics tests failed\n", failures);
  return 1;
}
