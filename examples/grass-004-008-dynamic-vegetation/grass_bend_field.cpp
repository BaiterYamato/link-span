#include "grass_bend_field.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace grass {
namespace {
bool Finite(Vec2 v) noexcept { return std::isfinite(v.x) && std::isfinite(v.z); }
bool Finite(Vec3 v) noexcept { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
double Length(Vec2 v) noexcept { return std::hypot(double(v.x), double(v.z)); }
Vec2 Limit(Vec2 v, float limit) noexcept {
    const double length = Length(v);
    if (length <= limit || length == 0.0) return v;
    const double s = double(limit) / length;
    return {float(v.x * s), float(v.z * s)};
}
Vec2 Direction(double x, double z) noexcept {
    const double length = std::hypot(x, z);
    return length > 0.0 ? Vec2{float(x / length), float(z / length)} : Vec2{1.0f, 0.0f};
}
float Weight(double distance, float radius) noexcept {
    const float t = float(std::clamp(1.0 - distance / radius, 0.0, 1.0));
    return t * t * (3.0f - 2.0f * t);
}
bool Coordinate(double v, float spacing) noexcept {
    return std::isfinite(v) && std::abs(v / spacing) <= 1.0e9;
}
BendConfig Validate(BendConfig c) {
    const auto positive = [](float v) { return std::isfinite(v) && v > 0.0f; };
    const double h = c.stepSeconds;
    if (c.side < 2 || c.side > 1024 || !positive(c.spacing) || c.spacing < 0.01f || c.spacing > 4096.0f ||
        !positive(c.stepSeconds) || c.stepSeconds > 1.0f || !positive(c.stiffness) || c.stiffness > 1.0e6f ||
        !positive(c.damping) || c.damping > 1.0e6f || !positive(c.maxDeflection) || c.maxDeflection > 1.0e6f ||
        !positive(c.maxSpeed) || c.maxSpeed > 1.0e6f || !positive(c.maxAcceleration) || c.maxAcceleration > 1.0e6f ||
        double(c.stiffness) * h * h + 2.0 * c.damping * h >= 4.0) {
        throw std::invalid_argument("Parametros inseguros para BendField");
    }
    return c;
}
} // namespace

Vec3 ApplyToBlade(const Blade& base, float normalizedHeight, Vec2 displacement) noexcept {
    if (!Finite(base.root) || !Finite(base.tip) || !Finite(displacement) || !std::isfinite(normalizedHeight))
        return base.root;
    const double t = std::clamp(double(normalizedHeight), 0.0, 1.0);
    const double x = double(base.tip.x) - base.root.x;
    const double y = double(base.tip.y) - base.root.y;
    const double z = double(base.tip.z) - base.root.z;
    const double length = std::hypot(x, y, z);
    const double dx = x + displacement.x, dz = z + displacement.z;
    const double targetLength = std::hypot(dx, y, dz);
    // Cancelamento exato de uma haste horizontal: preserva direção original.
    if (targetLength == 0.0) return {float(base.root.x + t*x), float(base.root.y + t*y), float(base.root.z + t*z)};
    const double scale = t * length / targetLength;
    return {float(base.root.x + dx*scale), float(base.root.y + y*scale), float(base.root.z + dz*scale)};
}

BendField::BendField(BendConfig config) : config_(Validate(config)), cells_(config_.side * config_.side) {
    Reset();
}

std::size_t BendField::Index(std::size_t x, std::size_t z) const noexcept {
    // x/z e ringX/Z estao em [0,side): no maximo uma volta, sem divisao inteira.
    const std::size_t rawX = x + ringX_, rawZ = z + ringZ_;
    const std::size_t wrappedX = rawX >= config_.side ? rawX - config_.side : rawX;
    const std::size_t wrappedZ = rawZ >= config_.side ? rawZ - config_.side : rawZ;
    return wrappedZ * config_.side + wrappedX;
}
const BendCell& BendField::Cell(std::size_t x, std::size_t z) const noexcept {
    assert(x < config_.side && z < config_.side);
    return cells_[Index(x, z)];
}
double BendField::WorldX(std::size_t x) const noexcept { return (double(originX_) + double(x)) * config_.spacing; }
double BendField::WorldZ(std::size_t z) const noexcept { return (double(originZ_) + double(z)) * config_.spacing; }

void BendField::Reset(double playerX, double playerZ) noexcept {
    if (!Coordinate(playerX, config_.spacing) || !Coordinate(playerZ, config_.spacing)) playerX = playerZ = 0.0;
    originX_ = std::int64_t(std::floor(playerX / config_.spacing)) - std::int64_t(config_.side / 2);
    originZ_ = std::int64_t(std::floor(playerZ / config_.spacing)) - std::int64_t(config_.side / 2);
    ringX_ = ringZ_ = 0;
    std::fill(cells_.begin(), cells_.end(), BendCell{});
}

void BendField::Follow(double playerX, double playerZ) noexcept {
    if (!Coordinate(playerX, config_.spacing) || !Coordinate(playerZ, config_.spacing)) return;
    const auto n = std::int64_t(config_.side);
    const auto newX = std::int64_t(std::floor(playerX / config_.spacing)) - n/2;
    const auto newZ = std::int64_t(std::floor(playerZ / config_.spacing)) - n/2;
    const auto dx = newX - originX_, dz = newZ - originZ_;
    if (dx == 0 && dz == 0) return;
    if (std::abs(dx) >= n || std::abs(dz) >= n) { Reset(playerX, playerZ); return; }
    ringX_ = std::size_t((std::int64_t(ringX_) + dx + n) % n);
    ringZ_ = std::size_t((std::int64_t(ringZ_) + dz + n) % n);
    for (std::size_t z = 0; z < config_.side; ++z) {
        for (std::size_t x = 0; x < config_.side; ++x) {
            const auto oldX = std::int64_t(x) + dx, oldZ = std::int64_t(z) + dz;
            if (oldX < 0 || oldX >= n || oldZ < 0 || oldZ >= n) cells_[Index(x, z)] = {};
        }
    }
    originX_ = newX; originZ_ = newZ;
}

BendField::Bounds BendField::EventBounds(Vec2 p, float radius) const noexcept {
    if (!Finite(p) || !std::isfinite(radius) || radius <= 0.0f ||
        !Coordinate(p.x, config_.spacing) || !Coordinate(p.z, config_.spacing)) return {};
    const auto begin = [this](double value) {
        return std::size_t(std::clamp(std::ceil(value), 0.0, double(config_.side)));
    };
    const auto end = [this](double value) {
        return std::size_t(std::clamp(std::floor(value) + 1.0, 0.0, double(config_.side)));
    };
    return {begin((double(p.x)-radius)/config_.spacing - double(originX_)),
            begin((double(p.z)-radius)/config_.spacing - double(originZ_)),
            end((double(p.x)+radius)/config_.spacing - double(originX_)),
            end((double(p.z)+radius)/config_.spacing - double(originZ_))};
}

void BendField::PushCapsule(Vec2 position, float radius, Vec2 velocity) noexcept {
    if (!Finite(velocity)) return;
    velocity = Limit(velocity, config_.maxSpeed);
    const auto b = EventBounds(position, radius);
    for (std::size_t z=b.z0; z<b.z1; ++z) for (std::size_t x=b.x0; x<b.x1; ++x) {
        const double dx=WorldX(x)-position.x, dz=WorldZ(z)-position.z;
        const double distance=std::hypot(dx,dz);
        if (distance >= radius) continue;
        const Vec2 dir = distance > 0.0 ? Direction(dx,dz) : Direction(velocity.x,velocity.z);
        const float w = Weight(distance,radius);
        const float pressure = config_.stiffness * config_.maxDeflection * w;
        auto& c = cells_[Index(x,z)];
        // Movimento arrasta no sentido da passagem, além da pressão radial estática.
        const Vec2 a{c.acceleration.x + dir.x*pressure + 0.35f*config_.damping*velocity.x*w,
                     c.acceleration.z + dir.z*pressure + 0.35f*config_.damping*velocity.z*w};
        c.acceleration = Limit(a,config_.maxAcceleration);
    }
}

void BendField::Impulse(BendCell& c, Vec2 direction, float force) noexcept {
    c.velocity = Limit({c.velocity.x + direction.x*force, c.velocity.z + direction.z*force}, config_.maxSpeed);
}

void BendField::PushArc(Vec2 origin, Vec2 direction, float radius, float angle, float force) noexcept {
    constexpr float tau = 2.0f * std::numbers::pi_v<float>;
    if (!Finite(direction) || Length(direction)==0.0 || !std::isfinite(angle) || angle<=0.0f || angle>tau ||
        !std::isfinite(force) || force<0.0f) return;
    direction = Direction(direction.x,direction.z);
    force = std::min(force,config_.maxSpeed);
    const double cosine = std::cos(double(angle)*0.5);
    const auto b = EventBounds(origin,radius);
    for (std::size_t z=b.z0; z<b.z1; ++z) for (std::size_t x=b.x0; x<b.x1; ++x) {
        const double dx=WorldX(x)-origin.x, dz=WorldZ(z)-origin.z;
        const double d=std::hypot(dx,dz);
        if (d==0.0 || d>=radius || (dx*direction.x+dz*direction.z)/d < cosine) continue;
        Impulse(cells_[Index(x,z)],Direction(dx,dz),force*Weight(d,radius));
    }
}

void BendField::PushRadial(Vec2 origin, float radius, float force) noexcept {
    if (!std::isfinite(force) || force<0.0f) return;
    force = std::min(force,config_.maxSpeed);
    const auto b = EventBounds(origin,radius);
    for (std::size_t z=b.z0; z<b.z1; ++z) for (std::size_t x=b.x0; x<b.x1; ++x) {
        const double dx=WorldX(x)-origin.x, dz=WorldZ(z)-origin.z;
        const double d=std::hypot(dx,dz);
        if (d>=radius) continue;
        Impulse(cells_[Index(x,z)],Direction(dx,dz),force*Weight(d,radius));
    }
}

void BendField::Step() noexcept {
    const float h=config_.stepSeconds;
    for (auto& c : cells_) {
        // Zero exato e um ponto fixo do solver. Nunca interromper uma cauda nao nula.
        if (c.displacement.x == 0.0f && c.displacement.z == 0.0f &&
            c.velocity.x == 0.0f && c.velocity.z == 0.0f &&
            c.acceleration.x == 0.0f && c.acceleration.z == 0.0f) continue;
        c.velocity = Limit({c.velocity.x + (c.acceleration.x-config_.stiffness*c.displacement.x-config_.damping*c.velocity.x)*h,
                            c.velocity.z + (c.acceleration.z-config_.stiffness*c.displacement.z-config_.damping*c.velocity.z)*h},
                           config_.maxSpeed);
        c.displacement.x += c.velocity.x*h; c.displacement.z += c.velocity.z*h;
        c.acceleration = {};
        const double length=Length(c.displacement);
        if (length > config_.maxDeflection) {
            const auto dir=Direction(c.displacement.x,c.displacement.z);
            c.displacement = Limit(c.displacement,config_.maxDeflection);
            const float outward=c.velocity.x*dir.x+c.velocity.z*dir.z;
            if (outward>0.0f) { c.velocity.x-=outward*dir.x; c.velocity.z-=outward*dir.z; }
        }
    }
}

Vec2 BendField::Sample(double x, double z) const noexcept {
    if (!Coordinate(x,config_.spacing) || !Coordinate(z,config_.spacing)) return {};
    const double gx=x/config_.spacing-double(originX_), gz=z/config_.spacing-double(originZ_);
    const double last=double(config_.side-1);
    if (gx<0.0 || gz<0.0 || gx>last || gz>last) return {};
    const auto ix=std::min(std::size_t(std::floor(gx)),config_.side-2);
    const auto iz=std::min(std::size_t(std::floor(gz)),config_.side-2);
    const float tx=float(gx-double(ix)), tz=float(gz-double(iz));
    const auto a=Cell(ix,iz).displacement, b=Cell(ix+1,iz).displacement;
    const auto c=Cell(ix,iz+1).displacement, d=Cell(ix+1,iz+1).displacement;
    return {(a.x*(1-tx)+b.x*tx)*(1-tz)+(c.x*(1-tx)+d.x*tx)*tz,
            (a.z*(1-tx)+b.z*tx)*(1-tz)+(c.z*(1-tx)+d.z*tx)*tz};
}

} // namespace grass
