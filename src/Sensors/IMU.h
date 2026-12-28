#pragma once
#include <Arduino.h>
#include "Core/MadgwickFilter.h"

namespace Sensors {

/**
 * IMU : Représente un seul capteur QMI8658.
 * Gère la lecture brute I2C et son propre filtre Madgwick d'orientation.
 *
 * Câblage attendu :
 *   ADR = GND → adresse 0x6A (IMU_HEEL)
 *   ADR = VCC → adresse 0x6B (IMU_TOE)
 */
class IMU {
public:
    /** Plage accéléromètre QMI8658 (CTRL2 bits [6:4]). Défaut G2 pour rétro-compatibilité. */
    enum class AccelRange : uint8_t { G2 = 0, G4 = 1, G8 = 2, G16 = 3 };
    /** Plage gyroscope QMI8658 (CTRL3 bits [6:4]). Défaut DPS512 pour rétro-compatibilité. */
    enum class GyroRange : uint8_t { DPS256 = 4, DPS512 = 5, DPS1024 = 6, DPS2048 = 7 };

    // beta Madgwick : 0.033 = défaut stable, 0.1 = correction agressive du biais
    explicit IMU(float beta = 0.033f) : _filter(beta) {}

    /** Configure les plages pleine échelle (à appeler AVANT begin()). */
    void setRange(AccelRange accel, GyroRange gyro);

    bool begin(uint8_t addr);
    void update(float dt);
    void reset();

    // Données brutes (g / °/s)
    float ax, ay, az;
    float gx, gy, gz;

    // Données corrigées du biais (°/s)
    float gxc, gyc, gzc;

    // Orientation filtrée (degrés)
    float roll, pitch, yaw;

    bool isReady() const { return _ready; }

    /** Adresse I2C QMI8658 (ex. 0x6A / 0x6B) après begin(). */
    uint8_t address() const { return _addr; }

    /** Biais gyro estimé au boot (°/s), soustrait dans update() pour produire gxc,gyc,gzc. */
    void getGyroBias(float& bx, float& by, float& bz) const {
        bx = _gx_bias;
        by = _gy_bias;
        bz = _gz_bias;
    }

    /** Si true : après lecture brute, inverse ax/ay et gx/gy (rotation 180° dans le plan XY) avant biais et Madgwick. */
    void setInvertPlanXY(bool enabled) { _invert_plan_xy = enabled; }

    void setGyroBias(float x, float y, float z) {
        _gx_bias = x; _gy_bias = y; _gz_bias = z;
    }

    /**
     * Active le beta adaptatif sur le filtre Madgwick interne. Voir
     * MadgwickFilter::enableAdaptiveBeta() pour la sémantique.
     * Utile en snowboard pour ignorer l'accéléromètre quand la planche tourne.
     */
    void enableAdaptiveBeta(float low_beta = 0.02f, float high_beta = 0.10f,
                            float low_omega_dps = 5.f, float high_omega_dps = 30.f) {
        _filter.enableAdaptiveBeta(low_beta, high_beta, low_omega_dps, high_omega_dps);
    }

    /**
     * Active le gating accéléromètre sur Madgwick (ignore la gravité apparente
     * quand | ||a|| - 1g | dépasse tolG, ex. force centrifuge en carving).
     */
    void enableAccelGating(float tolG = 0.15f, float maxDevG = 0.45f,
                           float minBetaScale = 0.0f) {
        _filter.enableAccelGating(tolG, maxDevG, minBetaScale);
    }

    /** Quaternion Madgwick courant (unitaire), même convention que getRoll/getPitch/getYaw. */
    void getQuaternion(float& q0, float& q1, float& q2, float& q3) const {
        _filter.getQuaternion(q0, q1, q2, q3);
    }

private:
    uint8_t        _addr  = 0;
    bool           _ready = false;
    MadgwickFilter _filter;

    AccelRange _accelRange = AccelRange::G2;
    GyroRange  _gyroRange  = GyroRange::DPS512;
    float      _accelScale = 1.f / 16384.f;
    float      _gyroScale  = 1.f / 64.f;

    float _gx_bias = 0.f, _gy_bias = 0.f, _gz_bias = 0.f;
    bool            _invert_plan_xy = false;

    bool _readRaw();
};

} // namespace Sensors
