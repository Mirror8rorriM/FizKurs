#include "Rope.h"
#include <algorithm>

double Rope::radius(int i) const {
    return i == SEGMENTS && loaded ? LOAD_RADIUS : NODE_RADIUS;
}

// Initial rope is straight and tilted 55 degrees from vertical.
void Rope::reset(Vec2 start) {
    anchor = start;
    const double angle = 55.0 * 3.141592653589793 / 180.0;
    for (int i = 0; i <= SEGMENTS; i++) {
        points[i].pos = anchor + Vec2{sin(angle), -cos(angle)} * (i * LENGTH);
        points[i].vel = {0, 0};
        points[i].invMass = 1.0 / NODE_MASS;
    }
    updateMass();
    peakError = 0;
    time = 0;
}

void Rope::updateMass() {
    points[0].invMass = 0; // fixed end
    points[SEGMENTS].invMass = 1.0 / (NODE_MASS + (loaded ? loadMass : 0));
}

// Move neighboring points so their distance approaches LENGTH.
void Rope::correctDistance(int i) {
    Point& a = points[i];
    Point& b = points[i + 1];
    Vec2 delta = b.pos - a.pos;
    double d = sqrt(delta.x * delta.x + delta.y * delta.y);
    double sum = a.invMass + b.invMass;
    if (d < 1e-9 || sum == 0) return;

    Vec2 correction = delta * ((d - LENGTH) / (d * sum));
    a.pos = a.pos + correction * a.invMass;
    b.pos = b.pos - correction * b.invMass;
}

// The floor is y = 0; centers cannot go below their radii.
void Rope::correctFloor() {
    for (int i = 1; i <= SEGMENTS; i++) {
        if (points[i].pos.y < radius(i)) points[i].pos.y = radius(i);
    }
}

void Rope::step(double gravity) {
    Vec2 old[SEGMENTS + 1];
    points[0].pos = anchor;
    for (int i = 1; i <= SEGMENTS; i++) {
        old[i] = points[i].pos;
        points[i].vel = points[i].vel * DAMPING;
        points[i].vel.y -= gravity * DT;
        points[i].pos = points[i].pos + points[i].vel * DT;
    }

    // Position Based Dynamics: several passes over the constraints.
    for (int k = 0; k < iterations; k++) {
        for (int i = 0; i < SEGMENTS; i++) correctDistance(i);
        correctFloor();
    }

    // Recover velocities from the corrected positions.
    for (int i = 1; i <= SEGMENTS; i++) {
        points[i].vel = (points[i].pos - old[i]) * (1.0 / DT);
        if (points[i].pos.y <= radius(i) + 1e-9) {
            if (points[i].vel.y < 0) points[i].vel.y = 0;
            points[i].vel.x *= FLOOR_FRICTION;
        }
    }
    time += DT;
    peakError = std::max(peakError, error());
}

double Rope::error() const {
    double worst = 0;
    for (int i = 0; i < SEGMENTS; i++) {
        Vec2 d = points[i + 1].pos - points[i].pos;
        double e = fabs(sqrt(d.x * d.x + d.y * d.y) - LENGTH) / LENGTH;
        worst = std::max(worst, e);
    }
    return 100 * worst;
}
