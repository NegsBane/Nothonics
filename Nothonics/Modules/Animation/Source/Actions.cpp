#include <Nothonics/Animation/Actions.h>
#include <Nothonics/Core/Assert.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::animation {

namespace {
constexpr f32 kForever = 1e9f;
}

u32 Action::addSection(StringView name, const Clip& clip, f32 from, f32 to, f32 speed) {
    const u32 index = m_sections.size();
    if (index > 0 && m_sections.back().next == kEnd) m_sections.back().next = index;
    m_sections.push(Section{Name(name), &clip, from, to > 0.0f ? min(to, clip.duration) : clip.duration, max(speed, 1e-3f), kEnd});
    return index;
}

u32 Action::section(StringView name) const {
    const Name wanted(name);
    for (u32 i = 0; i < m_sections.size(); ++i) {
        if (m_sections[i].name == wanted) return i;
    }
    return kEnd;
}

ActionPlayer::Playing* ActionPlayer::find(ActionId id) {
    for (Playing& p : m_playing) {
        if (p.id == id) return &p;
    }
    return nullptr;
}

ActionId ActionPlayer::play(const Action& action, u32 section, f32 speed) {
    if (section >= action.sections().size()) return {};
    for (Playing& p : m_playing) {
        if (p.action->slot == action.slot) fadeOut(p, action.fadeIn, true); // hands over
    }
    Playing p;
    p.id = ActionId{++m_lastId};
    p.action = &action;
    for (const Action::Section& s : action.sections()) p.next.push(s.next);
    p.section = section;
    p.time = action.sections()[section].from;
    p.speed = speed;
    m_playing.push(static_cast<Playing&&>(p));
    return m_playing.back().id;
}

void ActionPlayer::fadeOut(Playing& p, f32 seconds, bool interrupted) {
    if (p.fadeOutRate == 0.0f) p.interrupted = interrupted;
    p.fadeOutRate = max(p.fadeOutRate, 1.0f / max(seconds, 1e-4f));
}

void ActionPlayer::stop(ActionId id, f32 fade) {
    if (Playing* p = find(id)) fadeOut(*p, fade < 0.0f ? p->action->fadeOut : fade, true);
}
void ActionPlayer::stopSlot(Name slot, f32 fade) {
    for (Playing& p : m_playing) {
        if (p.action->slot == slot) fadeOut(p, fade < 0.0f ? p.action->fadeOut : fade, true);
    }
}
void ActionPlayer::stopAll(f32 fade) {
    for (Playing& p : m_playing) fadeOut(p, fade < 0.0f ? p.action->fadeOut : fade, true);
}

bool ActionPlayer::isPlaying(ActionId id) const {
    const Playing* p = find(id);
    return p && p->fadeOutRate == 0.0f;
}

void ActionPlayer::setNext(ActionId id, u32 section, u32 next) {
    if (Playing* p = find(id); p && section < p->next.size()) p->next[section] = next;
}
void ActionPlayer::jumpTo(ActionId id, u32 section) {
    Playing* p = find(id);
    if (!p || section >= p->next.size()) return;
    p->section = section;
    p->time = p->action->sections()[section].from;
    p->begins = true;
}
void ActionPlayer::setSpeed(ActionId id, f32 speed) {
    if (Playing* p = find(id)) p->speed = max(speed, 0.0f);
}
u32 ActionPlayer::section(ActionId id) const {
    const Playing* p = find(id);
    return p ? p->section : Action::kEnd;
}
f32 ActionPlayer::time(ActionId id) const {
    const Playing* p = find(id);
    return p ? p->time : 0.0f;
}
f32 ActionPlayer::weight(ActionId id) const {
    const Playing* p = find(id);
    return p ? smoothstep(0.0f, 1.0f, p->fade) : 0.0f;
}

f32 ActionPlayer::remaining(const Playing& p) {
    const Array<Action::Section>& sections = p.action->sections();
    f32 sum = 0.0f;
    u32 at = p.section;
    for (u32 passed = 0; passed <= sections.size(); ++passed) {
        const Action::Section& s = sections[at];
        sum += (s.to - (passed == 0 ? p.time : s.from)) / s.speed;
        at = p.next[at];
        if (at >= sections.size()) return p.speed > 0.0f ? sum / p.speed : kForever;
    }
    return kForever; // goes round
}

void ActionPlayer::update(f32 dt, const Skeleton& skeleton, Pose& pose) {
    update(dt, skeleton, pose, [](const ClipEvent&) {});
}

void ActionPlayer::update(f32 dt, const Skeleton& skeleton, Pose& pose, FunctionRef<void(const ClipEvent&)> onEvent) {
    m_ended.clear();
    for (Playing& p : m_playing) {
        const Action& action = *p.action;
        const Array<Action::Section>& sections = action.sections();
        p.motion = {};
        const bool moves = action.rootMotion && !action.additive;
        // Through as many sections as the time reaches.
        f32 left = dt * p.speed;
        bool over = false;
        for (u32 guard = 0; guard < 64; ++guard) {
            const Action::Section& s = sections[p.section];
            const f32 before = p.time, reach = p.time + left * s.speed;
            p.time = min(reach, s.to);
            for (const ClipEvent& event : s.clip->events) {
                const bool due = (event.time > before || (p.begins && event.time == before)) && event.time <= p.time;
                if (due && !p.interrupted) onEvent(event);
            }
            p.begins = false;
            if (moves && p.time > before) p.motion = p.motion * animation::rootMotion(*s.clip, skeleton, before, p.time, action.rootMotionSettings);
            if (reach < s.to || left <= 0.0f) break;
            left = (reach - s.to) / s.speed;
            const u32 next = p.next[p.section];
            if (next >= sections.size()) {
                over = true;
                break;
            }
            p.section = next;
            p.time = sections[next].from;
            p.begins = true;
        }
        // Fades, so that the end of the last section is the end of the fade.
        if (p.fadeOutRate == 0.0f && action.fadeOut > 0.0f) {
            const f32 rest = remaining(p);
            if (rest <= action.fadeOut) fadeOut(p, max(rest + dt * (p.speed > 0.0f ? 1.0f : 0.0f), 1e-4f), false);
        }
        p.fade = p.fadeOutRate > 0.0f ? p.fade - p.fadeOutRate * dt : min(p.fade + (action.fadeIn > 0.0f ? dt / action.fadeIn : 1.0f), 1.0f);
        if (over && p.fadeOutRate == 0.0f) p.interrupted = false;
        if (over || (p.fadeOutRate > 0.0f && p.fade <= 0.0f)) p.fade = -1.0f; // gone
        const f32 weight = p.fade < 0.0f ? 0.0f : smoothstep(0.0f, 1.0f, p.fade);
        p.motionWeight = moves ? weight : 0.0f;
    }
    // Differences go on top of everything else.
    for (u32 pass = 0; pass < 2; ++pass) {
        for (const Playing& p : m_playing) {
            const Action& action = *p.action;
            if (p.fade <= 0.0f || action.additive != (pass == 1)) continue;
            const f32 weight = smoothstep(0.0f, 1.0f, p.fade);
            const Clip& clip = *action.sections()[p.section].clip;
            m_scratch.morphs.resize(pose.morphs.size());
            clip.sample(p.time, skeleton, m_scratch);
            if (p.motionWeight > 0.0f) removeRootMotion(clip, skeleton, p.time, m_scratch, action.rootMotionSettings);
            if (action.additive) addPose(pose, m_scratch, weight, pose, action.mask);
            else blend(pose, m_scratch, weight, pose, action.mask);
        }
    }
    for (u32 i = 0; i < m_playing.size();) {
        const Playing& p = m_playing[i];
        if (p.fade >= 0.0f) {
            ++i;
            continue;
        }
        m_ended.push(End{p.id, p.action, p.interrupted});
        m_playing.removeAt(i);
    }
}

bool ActionPlayer::moves() const {
    for (const Playing& p : m_playing) {
        if (p.motionWeight > 0.0f) return true;
    }
    return false;
}

Transform ActionPlayer::rootMotion(const Transform& base) const {
    Transform motion = base;
    for (const Playing& p : m_playing) {
        if (p.motionWeight <= 0.0f) continue;
        motion.translation = lerp(motion.translation, p.motion.translation, p.motionWeight);
        motion.rotation = nlerp(motion.rotation, p.motion.rotation, p.motionWeight);
    }
    return motion;
}

} // namespace nt::animation
