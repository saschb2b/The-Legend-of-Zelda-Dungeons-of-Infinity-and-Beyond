// The shader of what falls onto the carpet before the screens of the arcade (screen_light.h).
#pragma once

namespace beyond {

// Narrow at the machine and wide where it ends. The lip of the machine keeps some of it from its own foot.
constexpr const char* kScreenLightFragment = R"(
varying vec2 place;     // across it from -1 to 1, and down from the machine
varying vec4 tint;
uniform float Much;
void main() {
    float across = abs(place.x) / mix(0.62, 1.0, smoothstep(0.0, 0.7, place.y));
    float much = (1.0 - smoothstep(0.30, 1.0, across)) * smoothstep(-0.20, 0.20, place.y) * (1.0 - smoothstep(0.30, 1.0, place.y));
    gl_FragColor = vec4(tint.rgb * (much * Much), 0.0);
}
)";

}  // namespace beyond
