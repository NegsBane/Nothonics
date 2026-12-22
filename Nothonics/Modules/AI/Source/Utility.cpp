#include <Nothonics/AI/Utility.h>
#include <Nothonics/Math/Scalar.h>

namespace nt::ai {

f32 Curve::operator()(f32 x) const {
    x = saturate(x);
    if (isFalling) x = 1.0f - x;
    switch (kind) {
    case Kind::Power: return a == 1.0f ? x : pow(x, a);
    case Kind::Logistic: return 1.0f / (1.0f + exp(-b * (x - a)));
    case Kind::Bell: return exp(-square((x - a) / max(b, 1e-4f)));
    }
    return 0.0f;
}

u32 UtilityChooser::add(StringView name, f32 weight, f32 cooldown) {
    m_options.push({Name(name), weight, cooldown, {}});
    return m_options.size() - 1;
}

void UtilityChooser::consider(u32 option, StringView value, f32 low, f32 high, const Curve& curve) { m_options[option].considerations.push({Name(value), low, high, curve}); }

f32 UtilityChooser::score(u32 option, const Blackboard& memory) const {
    const Option& o = m_options[option];
    const u32 count = o.considerations.size();
    f32 product = 1.0f;
    for (const Consideration& c : o.considerations) {
        const Value& value = memory.get(c.value);
        const f32 number = value.type() == ValueType::Bool ? (value.asBool() ? c.high : c.low) : value.asNumber(c.low);
        product *= c.curve(c.high != c.low ? (number - c.low) / (c.high - c.low) : 0.0f);
    }
    // Every factor makes the product smaller: options with many of them must not lose for that.
    if (count > 1 && product > 0.0f) product = pow(product, 1.0f / static_cast<f32>(count));
    return product * o.weight;
}

u32 UtilityChooser::choose(const Blackboard& memory, UtilityState& state, f32 dt) const {
    Pcg32 unused;
    return choose(memory, state, dt, unused, 0.0f);
}

u32 UtilityChooser::choose(const Blackboard& memory, UtilityState& state, f32 dt, Pcg32& random, f32 variety) const {
    state.waits.resize(m_options.size());
    for (f32& wait : state.waits) wait = max(wait - dt, 0.0f);
    state.time += dt;
    Array<f32> scores;
    f32 best = 0.0f;
    u32 bestOption = kNone;
    for (u32 i = 0; i < m_options.size(); ++i) {
        f32 s = state.waits[i] > 0.0f ? 0.0f : score(i, memory);
        if (i == state.option) {
            if (s > 0.0f && state.time < leastTime) return i;
            s *= 1.0f + persistence;
        }
        scores.push(s);
        if (s > best) best = s, bestOption = i;
    }
    // One that is still good enough stays.
    if (variety > 0.0f && bestOption != kNone && (state.option == kNone || scores[state.option] < best * (1.0f - variety))) {
        f32 sum = 0.0f;
        for (const f32 s : scores) sum += s >= best * (1.0f - variety) ? s : 0.0f;
        f32 pick = random.nextFloat() * sum;
        for (u32 i = 0; i < scores.size(); ++i) {
            if (scores[i] < best * (1.0f - variety)) continue;
            bestOption = i;
            pick -= scores[i];
            if (pick < 0.0f) break;
        }
    } else if (variety > 0.0f && bestOption != kNone) {
        bestOption = state.option;
    }
    if (bestOption != state.option) {
        if (state.option < m_options.size()) state.waits[state.option] = m_options[state.option].cooldown;
        state.option = bestOption;
        state.time = 0.0f;
    }
    return bestOption;
}

} // namespace nt::ai
