#pragma once
#import <Foundation/Foundation.h>
// Generic SMAA high preset from the Theft4 foundation, translated by SPIRV-Cross.
// Original SMAA MIT notices: LICENSE.txt, AreaTex.h, SearchTex.h.
// smaa_shaders.inc SHA-256: 8816f214db8c6715857321aeef2a341a191ba0554a153c169926c2e816a153e2
static NSString* const kMCLASmaaSources[]={
@R"SMAA(
#pragma clang diagnostic ignored "-Wmissing-prototypes"
#pragma clang diagnostic ignored "-Wmissing-braces"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

template<typename T, size_t Num>
struct spvUnsafeArray
{
    T elements[Num ? Num : 1];
    
    thread T& operator [] (size_t pos) thread
    {
        return elements[pos];
    }
    constexpr const thread T& operator [] (size_t pos) const thread
    {
        return elements[pos];
    }
    
    device T& operator [] (size_t pos) device
    {
        return elements[pos];
    }
    constexpr const device T& operator [] (size_t pos) const device
    {
        return elements[pos];
    }
    
    constexpr const constant T& operator [] (size_t pos) const constant
    {
        return elements[pos];
    }
    
    threadgroup T& operator [] (size_t pos) threadgroup
    {
        return elements[pos];
    }
    constexpr const threadgroup T& operator [] (size_t pos) const threadgroup
    {
        return elements[pos];
    }
};

struct SmaaConstants
{
    float4 rt_metrics;
};

struct mclaSmaaEdge_out
{
    float2 output_edges [[color(0)]];
};

static inline __attribute__((always_inline))
void SMAAEdgeDetectionVS(thread const float2& texcoord, thread spvUnsafeArray<float4, 3>& offset, constant SmaaConstants& smaa_constants)
{
    offset[0] = fma(smaa_constants.rt_metrics.xyxy, float4(-1.0, 0.0, 0.0, -1.0), texcoord.xyxy);
    offset[1] = fma(smaa_constants.rt_metrics.xyxy, float4(1.0, 0.0, 0.0, 1.0), texcoord.xyxy);
    offset[2] = fma(smaa_constants.rt_metrics.xyxy, float4(-2.0, 0.0, 0.0, -2.0), texcoord.xyxy);
}

static inline __attribute__((always_inline))
float2 SMAALumaEdgeDetectionPS(thread const float2& texcoord, thread const spvUnsafeArray<float4, 3>& offset, texture2d<float> colorTex, sampler colorTexSmplr)
{
    float2 threshold = float2(0.100000001490116119384765625);
    float3 weights = float3(0.2125999927520751953125, 0.715200006961822509765625, 0.072200000286102294921875);
    float L = dot(colorTex.sample(colorTexSmplr, texcoord).xyz, weights);
    float Lleft = dot(colorTex.sample(colorTexSmplr, offset[0].xy).xyz, weights);
    float Ltop = dot(colorTex.sample(colorTexSmplr, offset[0].zw).xyz, weights);
    float2 _108 = abs(float2(L) - float2(Lleft, Ltop));
    float4 delta;
    delta.x = _108.x;
    delta.y = _108.y;
    float2 edges = step(threshold, delta.xy);
    if (dot(edges, float2(1.0)) == 0.0)
    {
        discard_fragment();
    }
    float Lright = dot(colorTex.sample(colorTexSmplr, offset[1].xy).xyz, weights);
    float Lbottom = dot(colorTex.sample(colorTexSmplr, offset[1].zw).xyz, weights);
    float2 _152 = abs(float2(L) - float2(Lright, Lbottom));
    delta.z = _152.x;
    delta.w = _152.y;
    float2 maxDelta = fast::max(delta.xy, delta.zw);
    float Lleftleft = dot(colorTex.sample(colorTexSmplr, offset[2].xy).xyz, weights);
    float Ltoptop = dot(colorTex.sample(colorTexSmplr, offset[2].zw).xyz, weights);
    float2 _189 = abs(float2(Lleft, Ltop) - float2(Lleftleft, Ltoptop));
    delta.z = _189.x;
    delta.w = _189.y;
    maxDelta = fast::max(maxDelta, delta.zw);
    float finalDelta = fast::max(maxDelta.x, maxDelta.y);
    edges *= step(float2(finalDelta), delta.xy * 2.0);
    return edges;
}

fragment mclaSmaaEdge_out mclaSmaaEdge(constant SmaaConstants& smaa_constants [[buffer(0)]], texture2d<float> color_gamma_tex [[texture(0)]], sampler color_gamma_texSmplr [[sampler(0)]], float4 gl_FragCoord [[position]])
{
    mclaSmaaEdge_out out = {};
    float2 texcoord = gl_FragCoord.xy * smaa_constants.rt_metrics.xy;
    float2 param = texcoord;
    spvUnsafeArray<float4, 3> param_1;
    SMAAEdgeDetectionVS(param, param_1, smaa_constants);
    spvUnsafeArray<float4, 3> offset = param_1;
    float2 param_2 = texcoord;
    spvUnsafeArray<float4, 3> param_3 = offset;
    float2 _238 = SMAALumaEdgeDetectionPS(param_2, param_3, color_gamma_tex, color_gamma_texSmplr);
    out.output_edges = _238;
    return out;
}

)SMAA",
@R"SMAA(
#pragma clang diagnostic ignored "-Wmissing-prototypes"
#pragma clang diagnostic ignored "-Wmissing-braces"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

template<typename T, size_t Num>
struct spvUnsafeArray
{
    T elements[Num ? Num : 1];
    
    thread T& operator [] (size_t pos) thread
    {
        return elements[pos];
    }
    constexpr const thread T& operator [] (size_t pos) const thread
    {
        return elements[pos];
    }
    
    device T& operator [] (size_t pos) device
    {
        return elements[pos];
    }
    constexpr const device T& operator [] (size_t pos) const device
    {
        return elements[pos];
    }
    
    constexpr const constant T& operator [] (size_t pos) const constant
    {
        return elements[pos];
    }
    
    threadgroup T& operator [] (size_t pos) threadgroup
    {
        return elements[pos];
    }
    constexpr const threadgroup T& operator [] (size_t pos) const threadgroup
    {
        return elements[pos];
    }
};

struct SmaaConstants
{
    float4 rt_metrics;
};

struct mclaSmaaWeight_out
{
    float4 output_weights [[color(0)]];
};

static inline __attribute__((always_inline))
void SMAABlendingWeightCalculationVS(thread const float2& texcoord, thread float2& pixcoord, thread spvUnsafeArray<float4, 3>& offset, constant SmaaConstants& smaa_constants)
{
    pixcoord = texcoord * smaa_constants.rt_metrics.zw;
    offset[0] = fma(smaa_constants.rt_metrics.xyxy, float4(-0.25, -0.125, 1.25, -0.125), texcoord.xyxy);
    offset[1] = fma(smaa_constants.rt_metrics.xyxy, float4(-0.125, -0.25, -0.125, 1.25), texcoord.xyxy);
    offset[2] = fma(smaa_constants.rt_metrics.xxyy, float4(-32.0, 32.0, -32.0, 32.0), float4(offset[0].xz, offset[1].yw));
}

static inline __attribute__((always_inline))
float2 SMAASearchDiag1(texture2d<float> edgesTex, sampler edgesTexSmplr, thread const float2& texcoord, thread const float2& dir, thread float2& e, constant SmaaConstants& smaa_constants)
{
    float4 coord = float4(texcoord, -1.0, 1.0);
    float3 t = float3(smaa_constants.rt_metrics.xy, 1.0);
    for (;;)
    {
        bool _257 = coord.z < 7.0;
        bool _264;
        if (_257)
        {
            _264 = coord.w > 0.89999997615814208984375;
        }
        else
        {
            _264 = _257;
        }
        if (_264)
        {
            float4 _270 = coord;
            float3 _272 = fma(t, float3(dir, 1.0), _270.xyz);
            coord.x = _272.x;
            coord.y = _272.y;
            coord.z = _272.z;
            e = edgesTex.sample(edgesTexSmplr, coord.xy, level(0.0)).xy;
            coord.w = dot(e, float2(0.5));
            continue;
        }
        else
        {
            break;
        }
    }
    return coord.zw;
}

static inline __attribute__((always_inline))
float4 SMAADecodeDiagBilinearAccess(thread float4& e)
{
    float4 _215 = e;
    float4 _217 = e;
    float2 _223 = _215.xz * abs((_217.xz * 5.0) - float2(3.75));
    e.x = _223.x;
    e.z = _223.y;
    return round(e);
}

static inline __attribute__((always_inline))
void SMAAMovc(thread const bool2& cond, thread float2& variable, thread const float2& value)
{
    if (cond.x)
    {
        variable.x = value.x;
    }
    if (cond.y)
    {
        variable.y = value.y;
    }
}

static inline __attribute__((always_inline))
float2 SMAAAreaDiag(texture2d<float> areaTex, sampler areaTexSmplr, thread const float2& dist, thread const float2& e, thread const float& offset)
{
    float2 texcoord = fma(float2(20.0), e, dist);
    texcoord = fma(float2(0.0062500000931322574615478515625, 0.001785714295692741870880126953125), texcoord, float2(0.00312500004656612873077392578125, 0.0008928571478463709354400634765625));
    texcoord.x += 0.5;
    texcoord.y += (0.14285714924335479736328125 * offset);
    return areaTex.sample(areaTexSmplr, texcoord, level(0.0)).xy;
}

static inline __attribute__((always_inline))
float2 SMAADecodeDiagBilinearAccess(thread float2& e)
{
    e.x *= abs((5.0 * e.x) - 3.75);
    return round(e);
}

static inline __attribute__((always_inline))
float2 SMAASearchDiag2(texture2d<float> edgesTex, sampler edgesTexSmplr, thread const float2& texcoord, thread const float2& dir, thread float2& e, constant SmaaConstants& smaa_constants)
{
    float4 coord = float4(texcoord, -1.0, 1.0);
    coord.x += (0.25 * smaa_constants.rt_metrics.x);
    float3 t = float3(smaa_constants.rt_metrics.xy, 1.0);
    for (;;)
    {
        bool _322 = coord.z < 7.0;
        bool _328;
        if (_322)
        {
            _328 = coord.w > 0.89999997615814208984375;
        }
        else
        {
            _328 = _322;
        }
        if (_328)
        {
            float4 _334 = coord;
            float3 _336 = fma(t, float3(dir, 1.0), _334.xyz);
            coord.x = _336.x;
            coord.y = _336.y;
            coord.z = _336.z;
            e = edgesTex.sample(edgesTexSmplr, coord.xy, level(0.0)).xy;
            float2 param = e;
            float2 _350 = SMAADecodeDiagBilinearAccess(param);
            e = _350;
            coord.w = dot(e, float2(0.5));
            continue;
        }
        else
        {
            break;
        }
    }
    return coord.zw;
}

static inline __attribute__((always_inline))
float2 SMAACalculateDiagWeights(texture2d<float> edgesTex, sampler edgesTexSmplr, texture2d<float> areaTex, sampler areaTexSmplr, thread const float2& texcoord, thread const float2& e, thread const float4& subsampleIndices, constant SmaaConstants& smaa_constants)
{
    float2 weights = float2(0.0);
    float4 d;
    float2 end;
    if (e.x > 0.0)
    {
        float2 param = texcoord;
        float2 param_1 = float2(-1.0, 1.0);
        float2 param_2;
        float2 _403 = SMAASearchDiag1(edgesTex, edgesTexSmplr, param, param_1, param_2, smaa_constants);
        end = param_2;
        d.x = _403.x;
        d.z = _403.y;
        d.x += float(end.y > 0.89999997615814208984375);
    }
    else
    {
        d.x = 0.0;
        d.z = 0.0;
    }
    float2 param_3 = texcoord;
    float2 param_4 = float2(1.0, -1.0);
    float2 param_5;
    float2 _427 = SMAASearchDiag1(edgesTex, edgesTexSmplr, param_3, param_4, param_5, smaa_constants);
    end = param_5;
    d.y = _427.x;
    d.w = _427.y;
    if ((d.x + d.y) > 2.0)
    {
        float4 coords = fma(float4((-d.x) + 0.25, d.x, d.y, (-d.y) - 0.25), smaa_constants.rt_metrics.xyxy, texcoord.xyxy);
        float2 _470 = edgesTex.sample(edgesTexSmplr, coords.xy, level(0.0), int2(-1, 0)).xy;
        float4 c;
        c.x = _470.x;
        c.y = _470.y;
        float2 _480 = edgesTex.sample(edgesTexSmplr, coords.zw, level(0.0), int2(1, 0)).xy;
        c.z = _480.x;
        c.w = _480.y;
        float4 param_6 = c;
        float4 _487 = SMAADecodeDiagBilinearAccess(param_6);
        c = float4(_487.y, _487.x, _487.w, _487.z);
        float2 cc = fma(float2(2.0), c.xz, c.yw);
        bool2 param_7 = step(float2(0.89999997615814208984375), d.zw) != float2(0.0);
        float2 param_8 = cc;
        float2 param_9 = float2(0.0);
        SMAAMovc(param_7, param_8, param_9);
        cc = param_8;
        float2 param_10 = d.xy;
        float2 param_11 = cc;
        float param_12 = subsampleIndices.z;
        weights += SMAAAreaDiag(areaTex, areaTexSmplr, param_10, param_11, param_12);
    }
    float2 param_13 = texcoord;
    float2 param_14 = float2(-1.0);
    float2 param_15;
    float2 _524 = SMAASearchDiag2(edgesTex, edgesTexSmplr, param_13, param_14, param_15, smaa_constants);
    end = param_15;
    d.x = _524.x;
    d.z = _524.y;
    if (edgesTex.sample(edgesTexSmplr, texcoord, level(0.0), int2(1, 0)).x > 0.0)
    {
        float2 param_16 = texcoord;
        float2 param_17 = float2(1.0);
        float2 param_18;
        float2 _542 = SMAASearchDiag2(edgesTex, edgesTexSmplr, param_16, param_17, param_18, smaa_constants);
        end = param_18;
        d.y = _542.x;
        d.w = _542.y;
        d.y += float(end.y > 0.89999997615814208984375);
    }
    else
    {
        d.y = 0.0;
        d.w = 0.0;
    }
    if ((d.x + d.y) > 2.0)
    {
        float4 coords_1 = fma(float4(-d.x, -d.x, d.y, d.y), smaa_constants.rt_metrics.xyxy, texcoord.xyxy);
        float4 c_1;
        c_1.x = edgesTex.sample(edgesTexSmplr, coords_1.xy, level(0.0), int2(-1, 0)).y;
        c_1.y = edgesTex.sample(edgesTexSmplr, coords_1.xy, level(0.0), int2(0, -1)).x;
        float2 _605 = edgesTex.sample(edgesTexSmplr, coords_1.zw, level(0.0), int2(1, 0)).yx;
        c_1.z = _605.x;
        c_1.w = _605.y;
        float2 cc_1 = fma(float2(2.0), c_1.xz, c_1.yw);
        bool2 param_19 = step(float2(0.89999997615814208984375), d.zw) != float2(0.0);
        float2 param_20 = cc_1;
        float2 param_21 = float2(0.0);
        SMAAMovc(param_19, param_20, param_21);
        cc_1 = param_20;
        float2 param_22 = d.xy;
        float2 param_23 = cc_1;
        float param_24 = subsampleIndices.w;
        weights += SMAAAreaDiag(areaTex, areaTexSmplr, param_22, param_23, param_24).yx;
    }
    return weights;
}

static inline __attribute__((always_inline))
float SMAASearchLength(texture2d<float> searchTex, sampler searchTexSmplr, thread const float2& e, thread const float& offset)
{
    float2 scale = float2(33.0, -33.0);
    float2 bias0 = float2(66.0, 33.0) * float2(offset, 1.0);
    scale += float2(-1.0, 1.0);
    bias0 += float2(0.5, -0.5);
    scale *= float2(0.015625, 0.0625);
    bias0 *= float2(0.015625, 0.0625);
    return searchTex.sample(searchTexSmplr, fma(scale, e, bias0), level(0.0)).x;
}

static inline __attribute__((always_inline))
float SMAASearchXLeft(texture2d<float> edgesTex, sampler edgesTexSmplr, texture2d<float> searchTex, sampler searchTexSmplr, thread float2& texcoord, thread const float& end, constant SmaaConstants& smaa_constants)
{
    float2 e = float2(0.0, 1.0);
    for (;;)
    {
        bool _684 = texcoord.x > end;
        bool _691;
        if (_684)
        {
            _691 = e.y > 0.828100025653839111328125;
        }
        else
        {
            _691 = _684;
        }
        bool _697;
        if (_691)
        {
            _697 = e.x == 0.0;
        }
        else
        {
            _697 = _691;
        }
        if (_697)
        {
            e = edgesTex.sample(edgesTexSmplr, texcoord, level(0.0)).xy;
            texcoord = fma(float2(-2.0, -0.0), smaa_constants.rt_metrics.xy, texcoord);
            continue;
        }
        else
        {
            break;
        }
    }
    float2 param = e;
    float param_1 = 0.0;
    float offset = fma(-2.007874011993408203125, SMAASearchLength(searchTex, searchTexSmplr, param, param_1), 3.25);
    return fma(smaa_constants.rt_metrics.x, offset, texcoord.x);
}

static inline __attribute__((always_inline))
float SMAASearchXRight(texture2d<float> edgesTex, sampler edgesTexSmplr, texture2d<float> searchTex, sampler searchTexSmplr, thread float2& texcoord, thread const float& end, constant SmaaConstants& smaa_constants)
{
    float2 e = float2(0.0, 1.0);
    for (;;)
    {
        bool _735 = texcoord.x < end;
        bool _741;
        if (_735)
        {
            _741 = e.y > 0.828100025653839111328125;
        }
        else
        {
            _741 = _735;
        }
        bool _747;
        if (_741)
        {
            _747 = e.x == 0.0;
        }
        else
        {
            _747 = _741;
        }
        if (_747)
        {
            e = edgesTex.sample(edgesTexSmplr, texcoord, level(0.0)).xy;
            texcoord = fma(float2(2.0, 0.0), smaa_constants.rt_metrics.xy, texcoord);
            continue;
        }
        else
        {
            break;
        }
    }
    float2 param = e;
    float param_1 = 0.5;
    float offset = fma(-2.007874011993408203125, SMAASearchLength(searchTex, searchTexSmplr, param, param_1), 3.25);
    return fma(-smaa_constants.rt_metrics.x, offset, texcoord.x);
}

static inline __attribute__((always_inline))
float2 SMAAArea(texture2d<float> areaTex, sampler areaTexSmplr, thread const float2& dist, thread const float& e1, thread const float& e2, thread const float& offset)
{
    float2 texcoord = fma(float2(16.0), round(float2(e1, e2) * 4.0), dist);
    texcoord = fma(float2(0.0062500000931322574615478515625, 0.001785714295692741870880126953125), texcoord, float2(0.00312500004656612873077392578125, 0.0008928571478463709354400634765625));
    texcoord.y = fma(0.14285714924335479736328125, offset, texcoord.y);
    return areaTex.sample(areaTexSmplr, texcoord, level(0.0)).xy;
}

static inline __attribute__((always_inline))
void SMAADetectHorizontalCornerPattern(texture2d<float> edgesTex, sampler edgesTexSmplr, thread float2& weights, thread const float4& texcoord, thread const float2& d)
{
    float2 leftRight = step(d, d.yx);
    float2 rounding = leftRight * 0.75;
    rounding /= float2(leftRight.x + leftRight.y);
    float2 factor = float2(1.0);
    factor.x -= (rounding.x * edgesTex.sample(edgesTexSmplr, texcoord.xy, level(0.0), int2(0, 1)).x);
    factor.x -= (rounding.y * edgesTex.sample(edgesTexSmplr, texcoord.zw, level(0.0), int2(1)).x);
    factor.y -= (rounding.x * edgesTex.sample(edgesTexSmplr, texcoord.xy, level(0.0), int2(0, -2)).x);
    factor.y -= (rounding.y * edgesTex.sample(edgesTexSmplr, texcoord.zw, level(0.0), int2(1, -2)).x);
    weights *= fast::clamp(factor, float2(0.0), float2(1.0));
}

static inline __attribute__((always_inline))
float SMAASearchYUp(texture2d<float> edgesTex, sampler edgesTexSmplr, texture2d<float> searchTex, sampler searchTexSmplr, thread float2& texcoord, thread const float& end, constant SmaaConstants& smaa_constants)
{
    float2 e = float2(1.0, 0.0);
    for (;;)
    {
        bool _783 = texcoord.y > end;
        bool _789;
        if (_783)
        {
            _789 = e.x > 0.828100025653839111328125;
        }
        else
        {
            _789 = _783;
        }
        bool _795;
        if (_789)
        {
            _795 = e.y == 0.0;
        }
        else
        {
            _795 = _789;
        }
        if (_795)
        {
            e = edgesTex.sample(edgesTexSmplr, texcoord, level(0.0)).xy;
            texcoord = fma(float2(-0.0, -2.0), smaa_constants.rt_metrics.xy, texcoord);
            continue;
        }
        else
        {
            break;
        }
    }
    float2 param = e.yx;
    float param_1 = 0.0;
    float offset = fma(-2.007874011993408203125, SMAASearchLength(searchTex, searchTexSmplr, param, param_1), 3.25);
    return fma(smaa_constants.rt_metrics.y, offset, texcoord.y);
}

static inline __attribute__((always_inline))
float SMAASearchYDown(texture2d<float> edgesTex, sampler edgesTexSmplr, texture2d<float> searchTex, sampler searchTexSmplr, thread float2& texcoord, thread const float& end, constant SmaaConstants& smaa_constants)
{
    float2 e = float2(1.0, 0.0);
    for (;;)
    {
        bool _830 = texcoord.y < end;
        bool _836;
        if (_830)
        {
            _836 = e.x > 0.828100025653839111328125;
        }
        else
        {
            _836 = _830;
        }
        bool _842;
        if (_836)
        {
            _842 = e.y == 0.0;
        }
        else
        {
            _842 = _836;
        }
        if (_842)
        {
            e = edgesTex.sample(edgesTexSmplr, texcoord, level(0.0)).xy;
            texcoord = fma(float2(0.0, 2.0), smaa_constants.rt_metrics.xy, texcoord);
            continue;
        }
        else
        {
            break;
        }
    }
    float2 param = e.yx;
    float param_1 = 0.5;
    float offset = fma(-2.007874011993408203125, SMAASearchLength(searchTex, searchTexSmplr, param, param_1), 3.25);
    return fma(-smaa_constants.rt_metrics.y, offset, texcoord.y);
}

static inline __attribute__((always_inline))
void SMAADetectVerticalCornerPattern(texture2d<float> edgesTex, sampler edgesTexSmplr, thread float2& weights, thread const float4& texcoord, thread const float2& d)
{
    float2 leftRight = step(d, d.yx);
    float2 rounding = leftRight * 0.75;
    rounding /= float2(leftRight.x + leftRight.y);
    float2 factor = float2(1.0);
    factor.x -= (rounding.x * edgesTex.sample(edgesTexSmplr, texcoord.xy, level(0.0), int2(1, 0)).y);
    factor.x -= (rounding.y * edgesTex.sample(edgesTexSmplr, texcoord.zw, level(0.0), int2(1)).y);
    factor.y -= (rounding.x * edgesTex.sample(edgesTexSmplr, texcoord.xy, level(0.0), int2(-2, 0)).y);
    factor.y -= (rounding.y * edgesTex.sample(edgesTexSmplr, texcoord.zw, level(0.0), int2(-2, 1)).y);
    weights *= fast::clamp(factor, float2(0.0), float2(1.0));
}

static inline __attribute__((always_inline))
float4 SMAABlendingWeightCalculationPS(thread const float2& texcoord, thread const float2& pixcoord, thread const spvUnsafeArray<float4, 3>& offset, texture2d<float> edgesTex, sampler edgesTexSmplr, texture2d<float> areaTex, sampler areaTexSmplr, texture2d<float> searchTex, sampler searchTexSmplr, thread const float4& subsampleIndices, constant SmaaConstants& smaa_constants)
{
    float4 weights = float4(0.0);
    float2 e = edgesTex.sample(edgesTexSmplr, texcoord).xy;
    if (e.y > 0.0)
    {
        float2 param = texcoord;
        float2 param_1 = e;
        float4 param_2 = subsampleIndices;
        float2 _1061 = SMAACalculateDiagWeights(edgesTex, edgesTexSmplr, areaTex, areaTexSmplr, param, param_1, param_2, smaa_constants);
        weights.x = _1061.x;
        weights.y = _1061.y;
        if (weights.x == (-weights.y))
        {
            float2 param_3 = offset[0].xy;
            float param_4 = offset[2].x;
            float _1082 = SMAASearchXLeft(edgesTex, edgesTexSmplr, searchTex, searchTexSmplr, param_3, param_4, smaa_constants);
            float3 coords;
            coords.x = _1082;
            coords.y = offset[1].y;
            float2 d;
            d.x = coords.x;
            float e1 = edgesTex.sample(edgesTexSmplr, coords.xy, level(0.0)).x;
            float2 param_5 = offset[0].zw;
            float param_6 = offset[2].y;
            float _1104 = SMAASearchXRight(edgesTex, edgesTexSmplr, searchTex, searchTexSmplr, param_5, param_6, smaa_constants);
            coords.z = _1104;
            d.y = coords.z;
            d = abs(round(fma(smaa_constants.rt_metrics.zz, d, -pixcoord.xx)));
            float2 sqrt_d = sqrt(d);
            float e2 = edgesTex.sample(edgesTexSmplr, coords.zy, level(0.0), int2(1, 0)).x;
            float2 param_7 = sqrt_d;
            float param_8 = e1;
            float param_9 = e2;
            float param_10 = subsampleIndices.y;
            float2 _1137 = SMAAArea(areaTex, areaTexSmplr, param_7, param_8, param_9, param_10);
            weights.x = _1137.x;
            weights.y = _1137.y;
            coords.y = texcoord.y;
            float2 param_11 = weights.xy;
            float4 param_12 = coords.xyzy;
            float2 param_13 = d;
            SMAADetectHorizontalCornerPattern(edgesTex, edgesTexSmplr, param_11, param_12, param_13);
            weights.x = param_11.x;
            weights.y = param_11.y;
        }
        else
        {
            e.x = 0.0;
        }
    }
    if (e.x > 0.0)
    {
        float2 param_14 = offset[1].xy;
        float param_15 = offset[2].z;
        float _1174 = SMAASearchYUp(edgesTex, edgesTexSmplr, searchTex, searchTexSmplr, param_14, param_15, smaa_constants);
        float3 coords_1;
        coords_1.y = _1174;
        coords_1.x = offset[0].x;
        float2 d_1;
        d_1.x = coords_1.y;
        float e1_1 = edgesTex.sample(edgesTexSmplr, coords_1.xy, level(0.0)).y;
        float2 param_16 = offset[1].zw;
        float param_17 = offset[2].w;
        float _1196 = SMAASearchYDown(edgesTex, edgesTexSmplr, searchTex, searchTexSmplr, param_16, param_17, smaa_constants);
        coords_1.z = _1196;
        d_1.y = coords_1.z;
        d_1 = abs(round(fma(smaa_constants.rt_metrics.ww, d_1, -pixcoord.yy)));
        float2 sqrt_d_1 = sqrt(d_1);
        float e2_1 = edgesTex.sample(edgesTexSmplr, coords_1.xz, level(0.0), int2(0, 1)).y;
        float2 param_18 = sqrt_d_1;
        float param_19 = e1_1;
        float param_20 = e2_1;
        float param_21 = subsampleIndices.x;
        float2 _1229 = SMAAArea(areaTex, areaTexSmplr, param_18, param_19, param_20, param_21);
        weights.z = _1229.x;
        weights.w = _1229.y;
        coords_1.x = texcoord.x;
        float2 param_22 = weights.zw;
        float4 param_23 = coords_1.xyxz;
        float2 param_24 = d_1;
        SMAADetectVerticalCornerPattern(edgesTex, edgesTexSmplr, param_22, param_23, param_24);
        weights.z = param_22.x;
        weights.w = param_22.y;
    }
    return weights;
}

fragment mclaSmaaWeight_out mclaSmaaWeight(constant SmaaConstants& smaa_constants [[buffer(0)]], texture2d<float> edges_tex [[texture(0)]], texture2d<float> area_tex [[texture(1)]], texture2d<float> search_tex [[texture(2)]], sampler edges_texSmplr [[sampler(0)]], sampler area_texSmplr [[sampler(1)]], sampler search_texSmplr [[sampler(2)]], float4 gl_FragCoord [[position]])
{
    mclaSmaaWeight_out out = {};
    float2 texcoord = gl_FragCoord.xy * smaa_constants.rt_metrics.xy;
    float2 pixcoord = gl_FragCoord.xy;
    float2 param = texcoord;
    float2 param_1;
    spvUnsafeArray<float4, 3> param_2;
    SMAABlendingWeightCalculationVS(param, param_1, param_2, smaa_constants);
    pixcoord = param_1;
    spvUnsafeArray<float4, 3> offset = param_2;
    float2 param_3 = texcoord;
    float2 param_4 = pixcoord;
    spvUnsafeArray<float4, 3> param_5 = offset;
    float4 param_6 = float4(0.0);
    out.output_weights = SMAABlendingWeightCalculationPS(param_3, param_4, param_5, edges_tex, edges_texSmplr, area_tex, area_texSmplr, search_tex, search_texSmplr, param_6, smaa_constants);
    return out;
}

)SMAA",
@R"SMAA(
#pragma clang diagnostic ignored "-Wmissing-prototypes"

#include <metal_stdlib>
#include <simd/simd.h>

using namespace metal;

struct SmaaConstants
{
    float4 rt_metrics;
};

struct mclaSmaaNeighborhood_out
{
    float4 output_color [[color(0)]];
};

static inline __attribute__((always_inline))
void SMAANeighborhoodBlendingVS(thread const float2& texcoord, thread float4& offset, constant SmaaConstants& smaa_constants)
{
    offset = fma(smaa_constants.rt_metrics.xyxy, float4(1.0, 0.0, 0.0, 1.0), texcoord.xyxy);
}

static inline __attribute__((always_inline))
float3 smaa_srgb_to_linear(thread const float3& color)
{
    bool3 linear_segment = color <= float3(0.040449999272823333740234375);
    float3 low = color / float3(12.9200000762939453125);
    float3 high = powr((color + float3(0.054999999701976776123046875)) / float3(1.05499994754791259765625), float3(2.400000095367431640625));
    return select(high, low, linear_segment);
}

static inline __attribute__((always_inline))
float4 smaa_sample_srgb_linear(thread const float2& texcoord, texture2d<float> color_gamma_tex, sampler color_gamma_texSmplr)
{
    int2 extent = int2(color_gamma_tex.get_width(), color_gamma_tex.get_height());
    float2 texel_position = (texcoord * float2(extent)) - float2(0.5);
    int2 base = int2(floor(texel_position));
    float2 factor = fract(texel_position);
    int2 maximum = extent - int2(1);
    float4 encoded_00 = color_gamma_tex.read(uint2(clamp(base, int2(0), maximum)), 0);
    float4 encoded_10 = color_gamma_tex.read(uint2(clamp(base + int2(1, 0), int2(0), maximum)), 0);
    float4 encoded_01 = color_gamma_tex.read(uint2(clamp(base + int2(0, 1), int2(0), maximum)), 0);
    float4 encoded_11 = color_gamma_tex.read(uint2(clamp(base + int2(1), int2(0), maximum)), 0);
    float3 param = encoded_00.xyz;
    float4 linear_00 = float4(smaa_srgb_to_linear(param), encoded_00.w);
    float3 param_1 = encoded_10.xyz;
    float4 linear_10 = float4(smaa_srgb_to_linear(param_1), encoded_10.w);
    float3 param_2 = encoded_01.xyz;
    float4 linear_01 = float4(smaa_srgb_to_linear(param_2), encoded_01.w);
    float3 param_3 = encoded_11.xyz;
    float4 linear_11 = float4(smaa_srgb_to_linear(param_3), encoded_11.w);
    return mix(mix(linear_00, linear_10, float4(factor.x)), mix(linear_01, linear_11, float4(factor.x)), float4(factor.y));
}

static inline __attribute__((always_inline))
float3 smaa_linear_to_srgb(thread const float3& color)
{
    bool3 linear_segment = color <= float3(0.003130800090730190277099609375);
    float3 low = color * 12.9200000762939453125;
    float3 high = (powr(fast::max(color, float3(0.0)), float3(0.4166666567325592041015625)) * 1.05499994754791259765625) - float3(0.054999999701976776123046875);
    return select(high, low, linear_segment);
}

static inline __attribute__((always_inline))
float4 smaa_neighborhood_srgb(thread const float2& texcoord, thread const float4& offset, constant SmaaConstants& smaa_constants, texture2d<float> color_gamma_tex, sampler color_gamma_texSmplr, texture2d<float> blend_tex, sampler blend_texSmplr)
{
    float4 a;
    a.x = blend_tex.sample(blend_texSmplr, offset.xy).w;
    a.y = blend_tex.sample(blend_texSmplr, offset.zw).y;
    float2 _251 = blend_tex.sample(blend_texSmplr, texcoord).xz;
    a.w = _251.x;
    a.z = _251.y;
    if (dot(a, float4(1.0)) < 9.9999997473787516355514526367188e-06)
    {
        return color_gamma_tex.sample(color_gamma_texSmplr, texcoord, level(0.0));
    }
    bool horizontal = fast::max(a.x, a.z) > fast::max(a.y, a.w);
    float4 _283;
    if (horizontal)
    {
        _283 = float4(a.x, 0.0, a.z, 0.0);
    }
    else
    {
        _283 = float4(0.0, a.y, 0.0, a.w);
    }
    float4 blending_offset = _283;
    float2 _300;
    if (horizontal)
    {
        _300 = a.xz;
    }
    else
    {
        _300 = a.yw;
    }
    float2 blending_weight = _300;
    blending_weight /= float2(dot(blending_weight, float2(1.0)));
    float4 blending_coord = fma(blending_offset, float4(smaa_constants.rt_metrics.xy, -smaa_constants.rt_metrics.xy), texcoord.xyxy);
    float2 param = blending_coord.xy;
    float4 linear_a = smaa_sample_srgb_linear(param, color_gamma_tex, color_gamma_texSmplr);
    float2 param_1 = blending_coord.zw;
    float4 linear_b = smaa_sample_srgb_linear(param_1, color_gamma_tex, color_gamma_texSmplr);
    float3 linear_color = (linear_a.xyz * blending_weight.x) + (linear_b.xyz * blending_weight.y);
    float alpha = dot(blending_weight, float2(linear_a.w, linear_b.w));
    float3 param_2 = linear_color;
    return float4(smaa_linear_to_srgb(param_2), alpha);
}

fragment mclaSmaaNeighborhood_out mclaSmaaNeighborhood(constant SmaaConstants& smaa_constants [[buffer(0)]], texture2d<float> color_gamma_tex [[texture(0)]], texture2d<float> blend_tex [[texture(1)]], sampler color_gamma_texSmplr [[sampler(0)]], sampler blend_texSmplr [[sampler(1)]], float4 gl_FragCoord [[position]])
{
    mclaSmaaNeighborhood_out out = {};
    float2 texcoord = gl_FragCoord.xy * smaa_constants.rt_metrics.xy;
    float2 param = texcoord;
    float4 param_1;
    SMAANeighborhoodBlendingVS(param, param_1, smaa_constants);
    float4 offset = param_1;
    float2 param_2 = texcoord;
    float4 param_3 = offset;
    out.output_color = smaa_neighborhood_srgb(param_2, param_3, smaa_constants, color_gamma_tex, color_gamma_texSmplr, blend_tex, blend_texSmplr);
    return out;
}

)SMAA"
};
