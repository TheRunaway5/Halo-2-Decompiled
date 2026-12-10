// Campaign static BSP base draws use packed world vertices. Reproduce their
// clip position so Vulkan interpolates the independent depth varying on the
// same triangle. The raw screen position still owns authored W clipping.
layout(constant_id=5) const bool packedBspReceiverDepth=false;

float packedBspReceiverDpH(vec3 position,vec4 row) {
    vec4 product=h2MenuMultiply(vec4(position,1.0),row);
    precise float depth=(product.x+product.y)+product.z;
    depth+=row.w;
    return depth;
}

vec4 packedBspReceiverClip(vec3 position) {
    precise vec4 clip=vec4(packedBspReceiverDpH(position,vpConstant(0u)),
                           packedBspReceiverDpH(position,vpConstant(1u)),
                           packedBspReceiverDpH(position,vpConstant(2u)),
                           packedBspReceiverDpH(position,vpConstant(3u)));
    float reciprocal=1.0/clip.w;
    if(reciprocal>0.0 || floatBitsToUint(reciprocal)==0u)
        reciprocal=clamp(reciprocal,5.421010862427522e-20,1.8446744073709552e19);
    else if(!isnan(reciprocal))
        reciprocal=clamp(reciprocal,-1.8446744073709552e19,-5.421010862427522e-20);
    precise vec3 scaled=h2MenuMultiply(clip,vpConstant(10u)).xyz;
    precise vec3 screen=h2MenuMultiply(vec4(scaled,0.0),vec4(reciprocal)).xyz+vpConstant(11u).xyz;
    screen.xy=trunc(screen.xy*16.0)/16.0;
    float w=(clip.w<0.0?-1.0:1.0)*clamp(abs(clip.w),5.421010862427522e-20,1.8446744073709552e19);
    vec2 ndc=screen.xy*2.0/source.surfaceSize-1.0;
    return vec4(ndc*w,(screen.z/16777215.0)*w,w);
}
