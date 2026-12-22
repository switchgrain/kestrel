// The shader fixture: one triangle, shaded from a colour that Kestrel sends each frame. It proves
// the path from a .slang file to pixels on Direct3D 12 and on Vulkan, and nothing more; the 3D
// view's own shaders replace it.
//
// SDL's GPU layer fixes where a shader's resources go. A vertex shader's uniforms are in space 1
// and a fragment shader's in space 3; tools/shaders/generate.py checks that and counts them.

struct FixtureLook
{
    float4 colour;
};
ConstantBuffer<FixtureLook> look : register(b0, space3);

struct FixtureVertex
{
    float4 position : SV_Position;
    float3 weights : WEIGHTS; // 1 at this corner and 0 at the other two
};

static const float2 CORNERS[3] = { float2(0.0, 0.8), float2(0.8, -0.8), float2(-0.8, -0.8) };
static const float3 WEIGHTS[3] = { float3(1, 0, 0), float3(0, 1, 0), float3(0, 0, 1) };

[shader("vertex")]
FixtureVertex fixture_vertex(uint vertex : SV_VertexID)
{
    FixtureVertex result;
    result.position = float4(CORNERS[vertex], 0.0, 1.0);
    result.weights = WEIGHTS[vertex];
    return result;
}

// The colour is full at the top corner and fades towards the other two, so that a picture shows
// both that the uniform arrived and that values are interpolated across the triangle.
[shader("fragment")]
float4 fixture_fragment(FixtureVertex input) : SV_Target
{
    float strength = 0.35 + 0.65 * input.weights.x;
    return float4(look.colour.rgb * strength, look.colour.a);
}
