#pragma once
#include <StageKit/modules/mesh/Mesh.h>

namespace Bellworks {

// Turn a rolled lip and elliptical crown as one piece to keep the brass reflections continuous.
inline StageKit::Meshes::Data bellShell() {
    using namespace StageKit;
    vector<V> profile{{.14, .57}, {.9, .57}, {.98, .556}, {1.038, .51}, {1.078, .509},
                      {1.107, .531}, {1.12, .564}, {1.118, .598}, {1.1, .624}, {1.056, .65},
                      {1.022, .685}, {.998, .726}, {.987, .78}, {.985, .85}};
    for (int i = 1; i < 24; ++i) {
        float a = i * PI / 48;
        profile.push_back({.985f * cosf(a), .85f + .85f * sinf(a)});
    }
    Meshes::Data shell;
    constexpr unsigned sides = 96;
    for (unsigned i = 0; i < profile.size(); ++i) {
        V p = profile[i], d = norm(profile[min(i + 1, unsigned(profile.size() - 1))] -
                                   profile[i ? i - 1 : 0]);
        for (unsigned j = 0; j < sides; ++j) {
            float c = cosf(TAU * j / sides), s = sinf(TAU * j / sides);
            shell.vertices.push_back({{p.x * c, p.y, p.x * s}, {d.y * c, -d.x, d.y * s}});
            if (!i) continue;
            unsigned a = i * sides + j, b = i * sides + (j + 1) % sides;
            shell.indices.insert(shell.indices.end(), {a - sides, a, b, b, b - sides, a - sides});
        }
    }
    return shell;
}

// The final domino pushes the felt head from 15.7 to 60 degrees of fall.
inline void chime(float strike, float age) {
    using namespace StageKit;
    static const Meshes::Mesh shell(bellShell());
    M brass(0xffb54c, .83, .19), bronze(0xc77a30, .77, .29), ink(0x122337, .52, .28);
    M enamel(0x087a7b, .37, .21), felt(0xf0401e, .04, .7), ruby(0xfc3d18, .27, .18);
    auto disc = [](float y, float h, float r, M m) { rod({0, y}, {0, y + h}, r, m); };
    auto band = [](float y, float r, float w, M m) {
        push();
        move(0, y, 0);
        rx(PI / 2);
        ring({}, r, w, m);
        pop();
    };
    disc(0, .095, 1.165, ink);
    band(.091, 1.146, .047, brass);
    cone({0, .094}, {0, .285}, 1.162, 1.092, enamel);
    band(.263, 1.088, .023, brass);
    disc(.28, .052, 1.105, ink);
    cone({0, .33}, {0, .374}, 1.096, .98, ink);
    disc(.37, .32, .25, bronze);

    float t = max(0.f, age);
    push();
    move(0, 1.7, 0);
    rz(-.055f * expf(-5 * t) * sinf(50 * t));
    move(0, -1.7, 0);
    shell.draw(brass);
    band(.669, 1.034, .012, bronze);
    band(.708, 1.002, .008, bronze);
    disc(1.677, .066, .22, ink);
    band(1.738, .195, .026, brass);
    disc(1.74, .19, .098, bronze);
    disc(1.901, .072, .235, brass);
    ball({0, 1.965}, {.214, .092, .214}, ruby);
    pop();

    // Split the hinge so the falling domino passes between the two arms.
    float swing = mix(-.30f, .686f, strike) + .036f * sinf(PI * strike);
    if (age >= 0) swing = -.30f + .986f * expf(-8 * t) * (cosf(9 * t) + .35f * sinf(9 * t));
    push();
    move(-1.75, .28, 0);
    for (float side : {-1.f, 1.f}) {
        float z = .44f * side;
        box({0, -.215, z}, {.56, .13, .21}, ink, .04);
        box({0, -.087, z + .10f * side}, {.29, .35, .12}, enamel, .055);
        rod({0, 0, z - .063f * side}, {0, 0, z + .178f * side}, .12, brass);
        ball({0, 0, z + .178f * side}, .057, bronze);
    }
    rz(-swing);
    for (float z : {-.44f, .44f}) {
        box({0, .43, z}, {.116, .86, .1}, brass, .027);
        rod({0, .86, z - .076f}, {0, .86, z + .076f}, .114, ink);
    }
    rod({0, .86, -.534}, {0, .86, .534}, .067, brass);
    rod({0, .86, -.31}, {0, .86, .31}, .225, felt);
    for (float z : {-.338f, .338f}) rod({0, .86, z - .03f}, {0, .86, z + .03f}, .185, brass);
    pop();
}

} // namespace Bellworks
