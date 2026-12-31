#include <Nothonics/Runtime/Assets.h>
#include <Nothonics/Runtime/Mover.h>
#include <Nothonics/Runtime/CutsceneFile.h>
#include <Nothonics/Runtime/Overlay.h>
#include <Nothonics/Runtime/SceneFile.h>
#include <Nothonics/Runtime/Smashing.h>

// The engine's components in scenes: their names, and the names of their members. Values that are missing keep the defaults of
// the structures in Components.h and Assets.h.

namespace nt::runtime {

namespace {

constexpr const char* kLightTypes[] = {"Directional", "Point", "Spot", "SphereArea", "RectArea"};
constexpr const char* kProjections[] = {"Perspective", "Orthographic"};
constexpr const char* kPrimitives[] = {"Box", "Sphere", "Cylinder", "Cone", "Capsule", "Torus", "Plane"};
constexpr const char* kBodyTypes[] = {"Static", "Kinematic", "Dynamic"};
constexpr const char* kCombineModes[] = {"GeometricMean", "Average", "Minimum", "Multiply", "Maximum"};
constexpr const char* kJointTypes[] = {"Fixed", "Hinge", "BallAndSocket", "Slider", "Distance", "ConeTwist", "SixDof"};
constexpr const char* kMotions[] = {"Locked", "Limited", "Free"};
constexpr const char* kFieldTypes[] = {"Fluid", "Wind", "Directional", "Point", "Whirl"};
constexpr const char* kFieldFalloffs[] = {"None", "Linear", "InverseSquare"};
constexpr const char* kSoundFalloffs[] = {"Inverse", "Linear", "None"};

// --- Parts ------------------------------------------------------------------------------------------------------------

void describe(Fields& f, physics::Material& m) {
    f("friction", m.friction);
    f("restitution", m.restitution);
    f("rollingFriction", m.rollingFriction);
    f.choice("frictionCombine", m.frictionCombine, kCombineModes);
    f.choice("restitutionCombine", m.restitutionCombine, kCombineModes);
}

void describe(Fields& f, physics::CollisionFilter& filter) {
    f("layers", filter.layers);
    f("mask", filter.mask);
    f("group", filter.group);
}

void surface(Fields& f, physics::Material& material, physics::CollisionFilter& filter) {
    f.group("material", [&](Fields& in) { describe(in, material); });
    f.group("filter", [&](Fields& in) { describe(in, filter); });
}

// A shape without data of its own
void simpleShape(Fields& f, physics::Shape& shape) {
    using Type = physics::Shape::Type;
    constexpr const char* kShapes[] = {"Sphere", "Box", "Capsule"};
    if (!f.reading() && shape.type > Type::Capsule) return f.warn("only spheres, boxes and capsules can be saved: use a ColliderAsset");
    // Which one it is always is in the file.
    u32 kind = static_cast<u32>(shape.type);
    f.choice("shape", kind, kShapes);
    Vec3 halfExtents = shape.type == Type::Box ? shape.box.halfExtents : Vec3{0.5f};
    f32 radius = shape.type == Type::Sphere ? shape.sphere.radius : shape.type == Type::Capsule ? shape.capsule.radius : 0.5f;
    f32 halfHeight = shape.type == Type::Capsule ? shape.capsule.halfHeight : 0.5f;
    if (kind == static_cast<u32>(Type::Box)) f("halfExtents", halfExtents);
    else f("radius", radius);
    if (kind == static_cast<u32>(Type::Capsule)) f("halfHeight", halfHeight);
    if (!f.reading()) return;
    if (!(halfExtents.x > 0.0f && halfExtents.y > 0.0f && halfExtents.z > 0.0f && radius > 0.0f && halfHeight > 0.0f)) return f.warn("sizes must be more than 0");
    shape = kind == static_cast<u32>(Type::Box) ? physics::Shape::makeBox(halfExtents) : kind == static_cast<u32>(Type::Sphere) ? physics::Shape::makeSphere(radius) : physics::Shape::makeCapsule(halfHeight, radius);
}

void describe(Fields& f, physics::JointAxis& a) {
    f.choice("motion", a.motion, kMotions);
    f("lower", a.lower);
    f("upper", a.upper);
    f("motor", a.motor);
    f("targetVelocity", a.targetVelocity);
    f("targetPosition", a.targetPosition);
    f("frequency", a.frequency);
    f("dampingRatio", a.dampingRatio);
    f("maxForce", a.maxForce);
}

physics::JointDesc jointOfType(physics::JointType type) {
    using physics::JointDesc;
    switch (type) {
    case physics::JointType::Fixed: return JointDesc::fixed({}, {}, {});
    case physics::JointType::Hinge: return JointDesc::hinge({}, {}, {}, {1, 0, 0});
    case physics::JointType::BallAndSocket: return JointDesc::ballAndSocket({}, {}, {});
    case physics::JointType::Slider: return JointDesc::slider({}, {}, {}, {1, 0, 0});
    case physics::JointType::Distance: return JointDesc::distance({}, {}, {}, {});
    case physics::JointType::ConeTwist: return JointDesc::coneTwist({}, {}, {}, {1, 0, 0}, 0.5f, 0.5f, -0.5f, 0.5f);
    case physics::JointType::SixDof: return JointDesc::sixDof({}, {}, {});
    }
    return {};
}

// --- Components -------------------------------------------------------------------------------------------------------

void model(Fields& f, ModelAsset& m) {
    f("model", m.model);
    f("animation", m.animation);
    f("loops", m.loops);
    f("speed", m.speed);
    f("materials", m.materials); // by their numbers in the file; null: the file's
}

void scene(Fields& f, SceneAsset& s) { f("scene", s.scene); }

void scriptOf(Fields& f, Script& s) {
    f("script", s.script);
    f("properties", s.properties);
    f("always", s.always);
    f("active", s.active);
    f("state", s.state);
}

void primitive(Fields& f, Primitive& p) {
    f.choice("shape", p.shape, kPrimitives);
    f("size", p.size);
    f("material", p.material);
    f("layers", p.layers);
    f("castShadows", p.castShadows);
    f("visible", p.visible);
}

void light(Fields& f, LightSource& source) {
    render::LightDesc& l = source.light;
    f.choice("type", l.type, kLightTypes);
    f("color", l.color);
    f("intensity", l.intensity);
    f("range", l.range);
    f("innerAngle", l.innerAngle);
    f("outerAngle", l.outerAngle);
    f("radius", l.radius);
    f("height", l.height);
    f("castShadows", l.castShadows);
    f("baked", l.baked);
}

void sun(Fields& f, SunLight& s) {
    f("color", s.sun.color);
    f("illuminance", s.sun.illuminance);
    f("angularRadius", s.sun.angularRadius);
}

void camera(Fields& f, CameraView& c) {
    f.choice("projection", c.lens.projection, kProjections);
    f("fovY", c.lens.fovY);
    f("nearPlane", c.lens.nearPlane);
    f("farPlane", c.lens.farPlane);
    f("orthoHeight", c.lens.orthoHeight);
    f("exposureEv100", c.lens.exposureEv100);
    f("viewport", c.viewport);
    f("order", c.order);
    f("layers", c.layers);
    f("active", c.active);
}

void decal(Fields& f, DecalProjector& d) {
    f("color", d.decal.color);
    f("texture", d.decal.texture);
    f("roughness", d.decal.roughness);
    f("normalFade", d.decal.normalFade);
}

void probe(Fields& f, ReflectionProbe& p) {
    f("halfExtents", p.halfExtents);
    f("intensity", p.intensity);
    f("capture", p.capture);
}

void particles(Fields& f, ParticleEmitter& p) {
    render::ParticleEmitterDesc& e = p.emitter;
    f("position", e.position);
    f("radius", e.radius);
    f("direction", e.direction);
    f("spread", e.spread);
    f("speedMin", e.speedMin);
    f("speedMax", e.speedMax);
    f("drag", e.drag);
    f("rate", e.rate);
    f("lifetimeMin", e.lifetimeMin);
    f("lifetimeMax", e.lifetimeMax);
    f("sizeStart", e.sizeStart);
    f("sizeEnd", e.sizeEnd);
    f("colorStart", e.colorStart);
    f("colorEnd", e.colorEnd);
    f("intensity", e.intensity);
    f("gravity", e.gravity);
    f("groundHeight", e.groundHeight);
    f("softness", e.softness);
    f("nearFade", e.nearFade);
    f("stretch", e.stretch);
    f("additive", e.additive);
    f("lit", e.lit);
    f("enabled", e.enabled);
    f("capacity", e.capacity);
    f("burst", p.burst);
}

void panel(Fields& f, UiPanel& p) {
    f("size", p.size);
    f("pixelsPerMeter", p.pixelsPerMeter);
    f("scale", p.scale);
    f("reach", p.reach);
    f("brightness", p.brightness);
    f("layers", p.layers);
    f("visible", p.visible);
    f("facesCamera", p.facesCamera);
    f("twoSided", p.twoSided);
    f("onTop", p.onTop);
}

void layout(Fields& f, UiLayoutAsset& l) {
    f("layout", l.layout);
    f("order", l.order);
    f("scale", l.scale);
    f("visible", l.visible);
    f("takesInput", l.takesInput);
}

// Areas by their numbers in the navigation mesh
void area(Fields& f, u16& value) {
    u32 number = value;
    f("area", number);
    value = static_cast<u16>(min(number, 0xFFFFu));
}

void navMesh(Fields& f, NavMeshAsset& n) { f("mesh", n.mesh); }

void navBlocker(Fields& f, NavBlocker& b) {
    f("center", b.center);
    f("halfExtents", b.halfExtents);
    f("radius", b.radius);
    area(f, b.area);
    f("enabled", b.enabled);
    f("tolerance", b.tolerance);
}

void navConnector(Fields& f, NavConnector& c) {
    f("target", c.target);
    f("to", c.to);
    f("radius", c.radius);
    area(f, c.area);
    f("twoWay", c.twoWay);
    f("enabled", c.enabled);
}

void navAgent(Fields& f, NavAgent& a) {
    navigation::AgentDesc& d = a.agent;
    f("radius", d.radius);
    f("height", d.height);
    f("speed", d.speed);
    f("acceleration", d.acceleration);
    f("jumpSpeed", d.jumpSpeed);
    f("priority", d.priority);
    f("groups", d.groups);
    f("avoids", d.avoids);
    f("takesLinks", d.takesLinks);
    f("follow", a.follow);
    f("stopDistance", a.stopDistance);
    f("turnSpeed", a.turnSpeed);
    f("lift", a.lift);
}

void terrainSurface(Fields& f, TerrainAsset& t) {
    f("terrain", t.terrain);
    f("lodDistance", t.lodDistance);
    f("castShadows", t.castShadows);
    f("collides", t.collides);
    surface(f, t.material, t.filter);
}

void effect(Fields& f, EffectAsset& e) {
    f("effect", e.effect);
    f("playing", e.playing);
}

void sprite(Fields& f, SpriteAsset& s) {
    f("image", s.image);
    f("pixelArt", s.pixels); // instead: keeps its hard pixels
    f("size", s.sprite.size);
    f("origin", s.sprite.origin);
    f("uv", s.sprite.uv);
    f("color", s.sprite.color);
    f("layer", s.sprite.layer);
    f("visible", s.visible);
    f("unlit", s.unlit);
}

void light2D(Fields& f, LightSource2D& source) {
    render::Light2D& l = source.light;
    f("position", l.position);
    f("radius", l.radius);
    f("color", l.color);
    f("intensity", l.intensity);
    f("falloff", l.falloff);
    f("direction", l.direction);
    f("angle", l.angle);
    f("softness", l.softness);
    f("size", l.size);
    f("shadows", l.shadows);
    f("enabled", source.enabled);
}

void blocker2D(Fields& f, LightBlocker2D& b) {
    f("halfExtents", b.halfExtents);
    f("radius", b.radius);
    f("lit", b.lit);
}

void camera2D(Fields& f, Camera2DView& c) {
    f("viewHeight", c.viewHeight);
    f("ambient", c.ambient);
    f("active", c.active);
}

void collider(Fields& f, Collider& c) {
    simpleShape(f, c.shape);
    surface(f, c.material, c.filter);
    f("trigger", c.trigger);
}

void colliderAsset(Fields& f, ColliderAsset& c) {
    f("collider", c.collider);
    surface(f, c.material, c.filter);
    f("trigger", c.trigger);
}

void rigidBody(Fields& f, RigidBody& b) {
    f.choice("type", b.type, kBodyTypes);
    f("mass", b.mass);
    f("velocity", b.velocity);
    f("angularVelocity", b.angularVelocity);
    f("gravityScale", b.gravityScale);
    f("linearDamping", b.linearDamping);
    f("angularDamping", b.angularDamping);
    f("continuous", b.continuous);
    f("allowSleeping", b.allowSleeping);
    f("fixedRotation", b.fixedRotation);
}

// Where the entity is: its x axis is the hinge's or slider's axis. "axis" is the main one of those two, "linear" and
// "angular" are for SixDof and special cases.
void joint(Fields& f, BodyJoint& j) {
    f("a", j.a);
    f("b", j.b);
    physics::JointDesc& d = j.desc;
    if (f.reading()) j.here = true;
    else if (!j.here) f.warn("a joint whose places are not its entity's (BodyJoint::here) cannot be saved exactly");
    const physics::JointType before = d.type;
    f.choice("type", d.type, kJointTypes);
    const physics::JointDesc fresh = jointOfType(d.type);
    if (f.reading() && d.type != before) d = fresh;
    f.defaults(fresh, d);
    if (d.type == physics::JointType::Hinge) f.group("axis", [&](Fields& in) { describe(in, d.angular[0]); });
    if (d.type == physics::JointType::Slider) f.group("axis", [&](Fields& in) { describe(in, d.linear[0]); });
    const char* const names[] = {"linearX", "linearY", "linearZ", "angularX", "angularY", "angularZ"};
    for (u32 i = 0; i < 6; ++i) {
        if ((d.type == physics::JointType::Hinge && i == 3) || (d.type == physics::JointType::Slider && i == 0)) continue;
        f.group(names[i], [&](Fields& in) { describe(in, i < 3 ? d.linear[i] : d.angular[i - 3]); });
    }
    f("minDistance", d.minDistance);
    f("maxDistance", d.maxDistance);
    f("frequency", d.frequency);
    f("dampingRatio", d.dampingRatio);
    f("collideConnected", d.collideConnected);
    f("breakForce", d.breakForce);
    f("breakTorque", d.breakTorque);
}

void forceZone(Fields& f, ForceZone& z) {
    physics::ForceField& d = z.field;
    f.choice("type", d.type, kFieldTypes);
    f("enabled", d.enabled);
    f("everywhere", d.everywhere);
    if (!d.everywhere) f.group("volume", [&](Fields& in) { simpleShape(in, d.volume); });
    f("layers", d.layers);
    f("velocity", d.velocity);
    f("acceleration", d.acceleration);
    f("density", d.density);
    f("drag", d.drag);
    f("viscosity", d.viscosity);
    f("turningDrag", d.turningDrag);
    static constexpr const char* const kWaves[] = {"wave1", "wave2",  "wave3",  "wave4",  "wave5",  "wave6",  "wave7",  "wave8",
                                                   "wave9", "wave10", "wave11", "wave12", "wave13", "wave14", "wave15", "wave16"};
    static_assert(NT_ARRAY_COUNT(kWaves) == kMaxWaves);
    for (u32 i = 0; i < kMaxWaves; ++i) {
        f.group(kWaves[i], [&](Fields& in) {
            in("direction", d.waves[i].direction);
            in("height", d.waves[i].height);
            in("length", d.waves[i].length);
            in("speed", d.waves[i].speed);
            in("steepness", d.waves[i].steepness);
            in("phase", d.waves[i].phase);
        });
    }
    f("gusts", d.gusts);
    f("gustSize", d.gustSize);
    f("shelter", d.shelter);
    f("strength", d.strength);
    f("range", d.range);
    f.choice("falloff", d.falloff, kFieldFalloffs);
    f("radius", d.radius);
    f("inward", d.inward);
    f("lift", d.lift);
}

void health(Fields& f, Health& h) {
    f("now", h.now);
    f("most", h.most);
}

void healthBar(Fields& f, HealthBar& b) {
    const auto color = [&](const char* name, ui::Color& c) {
        LinearColor value = c.toLinear();
        f(name, value);
        if (f.reading()) c = ui::Color::fromLinear(value);
    };
    f("offset", b.offset);
    f("width", b.width);
    f("name", b.name);
    color("full", b.full);
    color("low", b.low);
    color("lost", b.lost);
    color("back", b.back);
    f("second", b.second);
    color("secondColor", b.secondColor);
    f("whenHurt", b.whenHurt);
    f("seconds", b.seconds);
    f("farthest", b.farthest);
    f("behindWalls", b.behindWalls);
    f("visible", b.visible);
}

void flicker(Fields& f, LightFlicker& l) {
    f("intensity", l.intensity);
    f("amount", l.amount);
    f("speed", l.speed);
    f("phase", l.phase);
    f("burns", l.burns);
}

void mover(Fields& f, Mover& m) {
    f("from", m.from);
    f("to", m.to);
    f("seconds", m.seconds);
    f("rest", m.rest);
    f("turn", m.turn);
    f("time", m.time);
    f("moves", m.moves);
}

void waterSurface(Fields& f, WaterSurface& w) {
    f("size", w.look.size);
    f("depth", w.depth);
    f("wind", w.sea.wind);
    f("waveHeight", w.sea.height);
    f("waveLength", w.sea.length);
    f("waveSpread", w.sea.spread);
    f("steepness", w.sea.steepness);
    f("variation", w.sea.variation);
    f("seed", w.sea.seed);
    f("resolution", w.look.resolution);
    f("scattering", w.look.scattering);
    f("absorption", w.look.absorption);
    f("roughness", w.look.roughness);
    f("refraction", w.look.refraction);
    f("foam", w.look.foam);
    f("ripples", w.look.ripples);
    f("underwater", w.look.underwater);
    f("visible", w.look.enabled);
    f("floats", w.floats);
    f("density", w.density);
    f("drag", w.drag);
    f("viscosity", w.viscosity);
    f("turningDrag", w.turningDrag);
    f("flow", w.flow);
}

void character(Fields& f, Character& c) {
    f("radius", c.desc.radius);
    f("halfHeight", c.desc.halfHeight);
    f("maxSlope", c.desc.maxSlope);
    f("stepHeight", c.desc.stepHeight);
    f("skin", c.desc.skin);
    f("pushForce", c.desc.pushForce);
    f("mass", c.desc.mass);
    f("keepsMomentum", c.desc.keepsMomentum);
    f("turnsWithGround", c.turnsWithGround);
    f("swimsAt", c.swimsAt);
    f("climbSpeed", c.climbSpeed);
    f.group("filter", [&](Fields& in) { describe(in, c.desc.filter); });
}

void ladder(Fields& f, Ladder& l) {
    f("foot", l.foot);
    f("top", l.top);
    f("reach", l.reach);
    f("leans", l.leans);
    f("enabled", l.enabled);
    f("rungs", l.rungs);
    f("rung", l.rung);
    f("next", l.next);
    f("ends", l.ends);
    f("width", l.width);
}

void collider2D(Fields& f, Collider2D& c) {
    using physics::Shape2D;
    constexpr const char* kShapes[] = {"Circle", "Capsule", "Polygon", "Segment", "Box"}; // boxes are saved as polygons
    Shape2D& s = c.shape;
    u32 kind = static_cast<u32>(s.type);
    f.choice("shape", kind, kShapes);
    Array<Vec2> points;
    for (u32 i = 0; i < s.count; ++i) points.push(s.points[i]);
    f32 radius = s.radius, angle = 0.0f;
    Vec2 halfExtents{0.5f, 0.5f}, center = points.empty() ? Vec2{} : points[0];
    if (kind == 4) {
        center = {};
        f("halfExtents", halfExtents);
        f("angle", angle);
    }
    if (kind == 0 || kind == 4) f("center", center);
    else f("points", points);
    f("radius", radius);
    if (f.reading()) {
        const u32 count = points.size();
        if (kind == 0) s = Shape2D::makeCircle(radius, center);
        else if (kind == 1 && count == 2) s = Shape2D::makeCapsule(points[0], points[1], radius);
        else if (kind == 2 && count >= 3) s = Shape2D::makePolygon(points.span(), radius);
        else if (kind == 3 && count == 2) s = Shape2D::makeSegment(points[0], points[1]);
        else if (kind == 4) s = Shape2D::makeBox(halfExtents, center, angle, radius);
        else f.warn("this shape needs other \"points\"");
    }
    f("density", c.desc.density);
    surface(f, c.desc.material, c.desc.filter);
    f("trigger", c.desc.trigger);
    f("oneWay", c.desc.oneWay);
}

void rigidBody2D(Fields& f, RigidBody2D& b) {
    f.choice("type", b.desc.type, kBodyTypes);
    f("velocity", b.desc.velocity);
    f("angularVelocity", b.desc.angularVelocity);
    f("gravityScale", b.desc.gravityScale);
    f("linearDamping", b.desc.linearDamping);
    f("angularDamping", b.desc.angularDamping);
    f("fixedRotation", b.desc.fixedRotation);
    f("continuous", b.desc.continuous);
    f("bullet", b.desc.bullet);
    f("allowSleeping", b.desc.allowSleeping);
}

void animation(Fields& f, AnimationAsset& a) {
    f("skeleton", a.skeleton);
    f("clip", a.clip);
    f("speed", a.speed);
    f("playing", a.playing);
}

void sound(Fields& f, AudioSource& s) {
    audio::VoiceDesc& v = s.voice;
    f("sound", s.asset);
    f("bus", s.bus);
    f("volume", v.volume);
    f("pitch", v.pitch);
    f("pan", v.pan);
    f("loop", v.loop);
    f("priority", v.priority);
    f("fadeIn", v.fadeIn);
    f("spatial", v.spatial);
    f.choice("falloff", v.falloff, kSoundFalloffs);
    f("minDistance", v.minDistance);
    f("maxDistance", v.maxDistance);
    f("rolloff", v.rolloff);
    f("doppler", v.doppler);
    f("coneInner", v.coneInner);
    f("coneOuter", v.coneOuter);
    f("coneVolume", v.coneVolume);
    f("playing", s.playing);
    f("occluded", s.occluded);
}

void cutscene(Fields& f, CutsceneAsset& c) {
    f("cutscene", c.cutscene);
    f("camera", c.camera);
    f("playing", c.playing);
    f("loops", c.loops);
    f("speed", c.speed);
}

void listener(Fields& f, AudioListener& l) { f("active", l.active); }

void saved(Fields& f, Saved& s) { f("id", s.id); }

} // namespace

void addEngineComponents(ComponentTypes& types) {
    types.add<ModelAsset>("Model", &model);
    types.add<SceneAsset>("Scene", &scene);
    types.add<Primitive>("Primitive", &primitive);
    types.add<LightSource>("Light", &light);
    types.add<SunLight>("Sun", &sun);
    types.add<CameraView>("Camera", &camera);
    types.add<DecalProjector>("Decal", &decal);
    types.add<ReflectionProbe>("ReflectionProbe", &probe);
    types.add<ParticleEmitter>("Particles", &particles);
    types.add<UiPanel>("Panel", &panel);
    types.add<UiLayoutAsset>("Layout", &layout);
    types.add<NavMeshAsset>("NavMesh", &navMesh);
    types.add<NavBlocker>("NavBlocker", &navBlocker);
    types.add<NavConnector>("NavConnector", &navConnector);
    types.add<NavAgent>("NavAgent", &navAgent);
    types.add<TerrainAsset>("Terrain", &terrainSurface);
    types.add<EffectAsset>("Effect", &effect);
    types.add<SpriteAsset>("Sprite", &sprite);
    types.add<LightSource2D>("Light2D", &light2D);
    types.add<LightBlocker2D>("LightBlocker2D", &blocker2D);
    types.add<Camera2DView>("Camera2D", &camera2D);
    types.add<ColliderAsset>("ColliderAsset", &colliderAsset);
    types.add<Collider>("Collider", &collider);
    types.add<RigidBody>("RigidBody", &rigidBody);
    types.add<BodyJoint>("Joint", &joint);
    types.add<ForceZone>("ForceZone", &forceZone);
    types.add<WaterSurface>("Water", &waterSurface);
    types.add<Character>("Character", &character);
    types.add<Ladder>("Ladder", &ladder);
    types.add<Health>("Health", &health);
    types.add<HealthBar>("HealthBar", &healthBar);
    types.add<LightFlicker>("Flicker", &flicker);
    types.add<Mover>("Mover", &mover);
    types.add<Collider2D>("Collider2D", &collider2D);
    types.add<RigidBody2D>("RigidBody2D", &rigidBody2D);
    types.add<AnimationAsset>("Animation", &animation);
    types.add<AudioSource>("Sound", &sound);
    types.add<AudioListener>("Listener", &listener);
    types.add<CutsceneAsset>("Cutscene", &cutscene);
    types.add<Script>("Script", &scriptOf);
    types.add<Saved>("Saved", &saved);
}

} // namespace nt::runtime
