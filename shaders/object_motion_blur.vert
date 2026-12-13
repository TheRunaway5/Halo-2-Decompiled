#version 450

layout(location=0) in vec3 currentPosition;
layout(location=1) in vec3 previousPosition;
layout(location=2) in uint sourceRaster;
layout(location=0) out vec4 currentClip;
layout(location=1) out vec4 previousClip;
layout(push_constant) uniform MotionBlur {
    mat4 matrix;
    ivec4 bounds;
    vec2 extent;
    float shutterFraction;
    float wDistance;
} blur;

void main() {
    // The two positions share the current camera's reference frame.
    currentClip = blur.matrix * vec4(currentPosition, 1.0);
    previousClip = blur.matrix * vec4(previousPosition, 1.0);
    gl_Position = currentClip;
    if (sourceRaster != 0u && currentClip.w > 0.0) {
        // Match c11 and sourceFinalWorldClip for authored vertex programs.
        // Quantize only raster coverage, never the velocity itself.
        vec2 pixel = (currentClip.xy / currentClip.w + 1.0) * 0.5 * blur.extent;
        vec2 window = trunc((pixel + 0.5) * 16.0) / 16.0;
        gl_Position.xy = (window * 2.0 / blur.extent - 1.0) * currentClip.w;
    }
}
