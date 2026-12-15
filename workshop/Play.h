#pragma once

#include "Parts.h"

namespace Bellworks::Workshop {
// A run refers to the current layout by piece index. Reset after editing the
// layout. No part of the trajectory depends on the order the rails were placed.
struct Play {
    Run run;
    vector<Motion> motion;
    int active = -1;
    string status;
    V focus;

    void reset(const Plan &plan, const Library &lib) {
        *this = {};
        motion.resize(plan.pieces.size());
        status = "Add a start gate";
        for (int i = 0; i < int(plan.pieces.size()); ++i) {
            const Piece &p = plan.pieces[i];
            if (p.part(lib).kind != Kind::Start) continue;
            active = i;
            run.marble = focus = p.p + V(0, 1.25);
            status = "Ready";
            break;
        }
    }
    void drop(const Plan &plan, const Library &lib, Foley &sound, int checkpoint = -1) {
        reset(plan, lib);
        if (checkpoint >= 0 && checkpoint < int(plan.pieces.size()) && checkpoint != active) {
            sound.play(Release);
            enter(plan, lib, checkpoint, 3);
            focus = run.marble;
        } else if (active >= 0) {
            run.drop(sound);
            run.marble = focus;
            status = "Release";
        }
    }
    float speed() const {
        if (run.phase == Phase::Drop) return gravity * max(0.f, run.clock - .1f);
        if (run.phase == Phase::Jump) return len(velocity);
        return run.speed;
    }
    void step(float dt, const Plan &plan, const Library &lib, Foley &sound) {
        if (!run.running()) return;
        run.time += dt;
        run.clock += dt;
        for (auto &m : motion) {
            if (m.trigger < 0) continue;
            m.trigger += dt;
            // Leave time to roll clear, then return the empty lift.
            if (m.lift > 0) m.lift = 1 - smooth(.35f, 1.1f, m.trigger);
        }
        const Piece &part = plan.pieces[active];
        Motion &m = motion[active];
        switch (run.phase) {
        case Phase::Drop: {
            m.gate = smooth(0, .17f, run.clock);
            float fall = max(0.f, run.clock - .1f);
            run.marble.y = part.p.y + 1.25f - .5f * gravity * fall * fall;
            if (run.marble.y <= part.p.y) {
                sound.play(Land);
                enter(plan, lib, active, 3);
            }
            break;
        }
        case Phase::Loop:
            ride(dt, plan, lib, sound);
            break;
        case Phase::Jump:
            flight(dt, plan, lib, sound);
            break;
        case Phase::Lift: {
            const Type &type = part.part(lib);
            float height = type.path.back().y;
            float duration = liftDuration(type);
            int tooth = int(4 * height * m.lift);
            m.lift = smooth(.16f, duration, run.clock);
            if (tooth != int(4 * height * m.lift)) sound.play(Tick);
            float u = sat((run.clock - .16f) / (duration - .16f));
            run.speed = height * 6 * u * (1 - u) / (duration - .16f);
            run.marble = part.world({1, height * m.lift});
            if (m.lift >= 1) {
                m.trigger = 0;
                sound.play(Latch);
                run.enter(Phase::Loop);
                segment = type.path.size() - 2;
                run.speed = 3.5f;
            }
            break;
        }
        case Phase::Chain:
            ending(dt, part, part.part(lib), m.trigger, sound);
            return;
        default:
            break;
        }
        focus = run.marble;
    }

  private:
    size_t segment = 0;
    float along = 0;
    V velocity, axle;
    bool lostLoop = false;

    void enter(const Plan &plan, const Library &lib, int i, float speed) {
        const Piece &p = plan.pieces[i];
        active = i;
        segment = 0;
        along = 0;
        if (p.part(lib).kind != Kind::Start) motion[i] = {};
        run.enter(Phase::Loop);
        run.marble = p.p;
        run.speed = speed;
        status = p.part(lib).name;
    }
    void stop(const char *reason) {
        run.enter(Phase::Done);
        run.speed = 0;
        status = reason;
    }
    void leave(V tangent, bool missedLoop) {
        velocity = tangent * run.speed;
        lostLoop = missedLoop;
        run.enter(Phase::Jump);
        status = missedLoop ? "Loop needs boost" : "Airborne";
    }

    void ride(float dt, const Plan &plan, const Library &lib, Foley &sound) {
        // Integrate each straight span analytically. Carry unused time through
        // the next span, even when one tick crosses several mesh samples.
        while (dt > 0) {
            const Piece &p = plan.pieces[active];
            const Type &type = p.part(lib);
            V a = type.path[segment], delta = type.path[segment + 1] - a;
            float span = len(delta);
            V local = norm(delta), d = rotate(local, p.dir);
            if (type.kind == Kind::Loop) {
                // On the inverted arc, gravity can supply more inward force
                // than the curve needs. An open rail cannot pull the ball back.
                if (run.speed * run.speed < -local.x * gravity * type.bend) return leave(d, true);
                V lateral = rotate({0, 0, 1}, p.dir);
                axle = norm(lateral - dot(lateral, d) * d);
            } else if (d.x * d.x + d.z * d.z < 1.e-6f) {
                // A custom guide can contain a vertical span. Carry its
                // previous lateral direction through the singularity.
                axle = norm(axle - dot(axle, d) * d);
            } else {
                axle = norm(cross(d, {0, 1, 0}));
            }

            // Solid sphere with rolling resistance. Side guides on the bends
            // scrub some of the speed of a fast approach.
            float accel = -rollingG * d.y - .12f;
            if (type.kind == Kind::Track && (type.turn || fabsf(local.z) > .05f))
                accel -= 2.f * max(0.f, run.speed - 4.2f);
            float slice = accel < 0 ? min(dt, -run.speed / accel) : dt;
            float ds = (run.speed + .5f * accel * slice) * slice;
            bool atEnd = ds >= span - along;
            if (atEnd) {
                ds = span - along;
                float v = sqrtf(max(0.f, run.speed * run.speed + 2 * accel * ds));
                slice = 2 * ds / max(.0001f, run.speed + v);
            }
            dt -= slice;
            run.speed = max(0.f, run.speed + accel * slice);
            run.s += ds;
            run.roll(ds, axle);
            along += ds;
            run.marble = p.world(a + local * along);
            Motion &m = motion[active];
            if (m.trigger < 0 && (type.kind == Kind::Boost || type.kind == Kind::Wheel) &&
                run.s >= type.path.back().x * .5f) {
                m.trigger = 0;
                if (type.kind == Kind::Boost) {
                    run.speed = max(run.speed, type.strength);
                    sound.play(Spring);
                } else {
                    run.speed *= .82f;
                    sound.play(Paddle);
                }
            }
            if (run.speed < .001f) return stop("Needs a boost");
            if (!atEnd) return;
            along = 0;
            ++segment;
            if (type.kind == Kind::Lift && segment == 1) {
                run.speed = 0;
                sound.play(Latch);
                return run.enter(Phase::Lift);
            }
            if (segment + 1 < type.path.size()) continue;
            if (finish(type)) {
                m.trigger = 0;
                run.speed = 0;
                sound.play(Paddle);
                return run.enter(Phase::Chain);
            }
            int next = nextPiece(plan, lib, active);
            if (next < 0) return leave(d, false);
            enter(plan, lib, next, run.speed);
        }
    }

    void flight(float dt, const Plan &plan, const Library &lib, Foley &sound) {
        V prev = run.marble;
        run.marble += velocity * dt - V(0, .5f * gravity * dt * dt);
        velocity.y -= gravity * dt;
        run.roll(dt * run.speed, axle);
        // An airborne marble can drop into the first metre of a separate
        // track. Test a swept crossing of the guide surface from above.
        V horizontal = norm({velocity.x, 0, velocity.z});
        for (int i = 0; i < int(plan.pieces.size()); ++i) {
            const Piece &p = plan.pieces[i];
            const Type &t = p.part(lib);
            if (i == active || t.kind == Kind::Start || len(run.marble - p.p) > 1.2f ||
                dot(horizontal, rotate({1}, p.dir)) < .85f)
                continue;
            float s = 0;
            for (size_t k = 0; k + 1 < t.path.size() && s < 1; ++k) {
                V a = p.world(t.path[k]), ab = p.world(t.path[k + 1]) - a;
                V d = norm(ab), side = norm(cross(d, {0, 1, 0})), up = cross(side, d);
                V offset = run.marble - a;
                float u = dot(offset, d);
                if (u >= 0 && u < len(ab) && s + u < 1 && dot(offset, up) <= 0 &&
                    dot(prev - a, up) >= 0 && fabsf(dot(offset, side)) < .16f && dot(velocity, d) > 0) {
                    enter(plan, lib, i, dot(velocity, d));
                    segment = k;
                    run.s = s + u;
                    along = u;
                    run.marble = a + d * u;
                    sound.play(Land);
                    return;
                }
                s += len(ab);
            }
        }
        bool onBoard = fabsf(run.marble.x) < plan.width * .5f && fabsf(run.marble.z) < plan.depth * .5f;
        float floor = radius + (onBoard ? table : 0.f);
        if (run.marble.y <= floor) {
            run.marble.y = floor;
            sound.play(Land);
            stop(lostLoop ? "Loop needs boost" : "Off track");
        }
    }

    void ending(float dt, const Piece &p, const Type &type, float age, Foley &sound) {
        bool chain = type.kind == Kind::Dominoes;
        float hit = chain ? chainHit : bellHit;
        if (chain) {
            for (int i = 0; i < tileCount; ++i) {
                float t = firstHit + tileDelay * i;
                if (age >= t && age - dt < t) sound.play(Domino);
            }
        }
        focus = p.world(mix(type.path.back(), bellPoint(type) + V(0, 1.25), sat(age / (hit + .12f))));
        if (age >= hit) {
            if (run.bellAge < 0) sound.play(Bell);
            run.bellAge = age - hit;
            status = "Final bell";
            if (run.bellAge >= 2.2f) stop("Run complete");
        }
    }
};
} // namespace Bellworks::Workshop
