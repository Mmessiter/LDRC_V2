namespace ElrsCrsf {
constexpr uint32_t MODEL_SETTLE_MS = 100;
constexpr uint32_t GROUND_STOOD_MS = 1500;
inline bool groundStood(uint32_t sinceGroundMs) { return sinceGroundMs >= GROUND_STOOD_MS; }
constexpr uint32_t LDRC_GIVEN_UP_MS = 10000;
inline bool linkMayChange(bool wantOn, bool isOn, bool settled, bool mayFly, bool ldrcFlies) { return wantOn != isOn && settled && (wantOn ? !ldrcFlies : !mayFly); }
inline bool ldrcHolds(bool held, bool connected, bool safetyDefined, bool safetyOffOrMotorOn, bool motorOn, uint32_t sinceConnectedMs)
{
    if (safetyDefined)
        return safetyOffOrMotorOn && (held || connected);
    return connected || (held && (motorOn || sinceConnectedMs < LDRC_GIVEN_UP_MS));
}
}
