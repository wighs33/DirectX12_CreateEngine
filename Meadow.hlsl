// 코드로 그린 초원을 그리는 Shader입니다. 웹 원본(three.js)의 GLSL을 HLSL로 옮겼습니다.
// 모든 자리와 방향은 초원 좌표입니다. 초원 좌표는 웹 원본과 같은 오른손 좌표계이고 y가 위입니다.
// C++이 초원 좌표를 엔진의 화면으로 보내는 행렬(meadowToClip)을 줍니다.
// 정점 Buffer를 Input Assembler로 넘기지 않고, Vertex Shader가 SV_VertexID로 Buffer에서 직접 읽습니다.

// 한 패스 동안 모든 그리기가 함께 쓰는 값입니다. C++의 MeadowFrameConstants와 배치가 같습니다.
cbuffer MeadowFrameBuffer : register(b0)
{
    // 초원 좌표를 이 패스의 Clip Space로 보냅니다. 먼 패스와 가까운 패스는 깊이 범위가 다릅니다.
    float4x4 meadowToClip;
    // 화면의 한 점을 초원 좌표로 되돌립니다. 하늘이 픽셀마다 바라보는 방향을 구할 때 씁니다.
    float4x4 clipToMeadow;
    // 초원 좌표를 해에서 본 깊이 지도(초원의 그림자 맵)로 보냅니다.
    float4x4 sunViewProjection;
    // 초원 좌표를 엔진의 그림자 맵으로 보냅니다. 캐릭터의 그림자가 풀밭에 떨어집니다.
    float4x4 engineShadowMatrix;
    float3 cameraPosition;
    float time;
    // 카메라의 오른쪽과 위쪽입니다. 꽃과 잎은 이 두 방향으로 펼쳐 늘 카메라를 봅니다.
    float3 cameraRight;
    float leafScale;
    float3 cameraUp;
    float airDensity;
    float3 cameraForward;
    // 카메라 앞쪽으로 이보다 가까운 물은 그리지 않습니다. 먼 패스에서 물이 두 번 섞이지 않게 합니다.
    float nearestWaterDistance;
    // 해를 향하는 방향입니다.
    float3 sunDirection;
    float waterLevel;
    float3 sunColor;
    float halfSize;
    float3 skyColor;
    float mapResolution;
    float3 airColor;
    float sunShadowTexel;
    float3 zenithColor;
    float engineShadowTexel;
    float3 horizonColor;
    // 실험실의 그림자 필터입니다. 0은 한 칸과만 견주고 1은 열여섯 자리의 평균(PCF)입니다.
    float engineShadowFilter;
    float2 wind;
    // 물 시뮬레이션 구간의 반 길이(u, v)입니다. 0이면 초원의 물을 비우는 구간이 없습니다.
    float2 fluidHalfSize;
    // 물 시뮬레이션 구간의 가운데(x, z)와 u 축 방향(x, z)입니다.
    float4 fluidFrame;
};

// 그리기마다 바꾸는 값 8개입니다. Buffer 없이 Root Signature에 바로 담깁니다.
// 풀과 꽃 : draw0 = (타일 크기, 사라지기 시작하는 거리, 다 사라지는 거리, 안쪽 빈 반지름)
//           draw1 = (풀잎 너비, 풀잎 높이, 거리마다 넓히는 비율, 0)
// 깃발 : draw0 = (깃대 끝 xyz, 돌린 각도)
cbuffer MeadowDrawBuffer : register(b1)
{
    float4 draw0;
    float4 draw1;
};

// MeadowShapes.h의 MeadowVertex와 배치가 같습니다.
struct MeadowVertex
{
    float3 position;
    float3 normal;
    // 땅은 쓰지 않고, 줄기와 바위는 (나무 껍질인지, 결의 크기, 씨앗, 이끼)를 담습니다.
    float4 kind;
};

StructuredBuffer<MeadowVertex> meadowVertices : register(t0);
// 풀, 잎, 벽돌의 인스턴스 값입니다. 종류마다 크기가 달라 바이트 단위로 읽습니다.
ByteAddressBuffer meadowInstances : register(t1);
// 땅의 높이와 종류(흙, 젖은 땅, 꽃, 풀), 풀밭의 색입니다.
Texture2D<float> heightMap : register(t2);
Texture2D<float4> kindMap : register(t3);
Texture2D<float4> colorMap : register(t4);
// 해에서 본 깊이(초원)와 엔진의 빛에서 본 깊이(캐릭터)입니다.
Texture2D<float> sunShadowMap : register(t5);
Texture2D<float> engineShadowMap : register(t6);

SamplerState pointClampSampler : register(s0);
SamplerState linearClampSampler : register(s1);
SamplerComparisonState shadowCompareSampler : register(s2);

// 화면 밖으로 보내 그리지 않게 하는 자리입니다. 세 정점이 모두 밖에 있으면 삼각형이 잘려 나갑니다.
static const float4 HiddenPosition = float4(2.0f, 2.0f, 2.0f, 1.0f);

// 사각형 하나를 두 삼각형으로 나누는 순서입니다.
static const float2 QuadCorners[4] =
{
    float2(-1.0f, -1.0f), float2(1.0f, -1.0f), float2(1.0f, 1.0f), float2(-1.0f, 1.0f)
};
static const uint QuadIndices[6] = { 0, 1, 2, 0, 2, 3 };

// ---------------------------------------------------------------------------
// 웹 원본의 공통 함수입니다.
// ---------------------------------------------------------------------------

// 좌표 두 개를 0~1의 고른 난수 하나로 바꿉니다.
float Hash12(float2 p)
{
    float3 p3 = frac(p.xyx * 0.1031f);
    p3 += dot(p3, p3.yzx + 33.33f);
    return frac((p3.x + p3.y) * p3.z);
}

// 격자점의 난수를 부드럽게 이어 붙인 값 노이즈입니다.
float ValueNoise(float2 p)
{
    const float2 i = floor(p);
    const float2 f = p - i;
    const float2 u = f * f * (3.0f - 2.0f * f);
    return lerp(
        lerp(Hash12(i), Hash12(i + float2(1.0f, 0.0f)), u.x),
        lerp(Hash12(i + float2(0.0f, 1.0f)), Hash12(i + float2(1.0f, 1.0f)), u.x),
        u.y);
}

// 크기가 반씩 줄어드는 노이즈 네 겹입니다. 구름과 먼 산의 얼룩에 씁니다.
float Fbm(float2 p)
{
    float sum = 0.0f;
    float amplitude = 0.5f;
    [unroll]
    for (int octave = 0; octave < 4; ++octave)
    {
        sum += amplitude * ValueNoise(p);
        p = p * 2.03f + 17.1f;
        amplitude *= 0.5f;
    }
    return sum / 0.9375f;
}

float2 MapUv(float2 xz)
{
    return (xz + halfSize) / (2.0f * halfSize);
}

// 높이 지도는 이웃한 네 칸을 직접 읽어 섞습니다. 실수 Texture의 선형 필터에 기대지 않습니다.
float GroundHeight(float2 xz)
{
    const float2 t = MapUv(xz) * mapResolution - 0.5f;
    const float2 i = floor(t);
    const float2 f = t - i;
    const int last = (int)mapResolution - 1;
    const int2 cell = (int2)i;
    const float a = heightMap.Load(int3(clamp(cell, 0, last), 0));
    const float b = heightMap.Load(int3(clamp(cell + int2(1, 0), 0, last), 0));
    const float c = heightMap.Load(int3(clamp(cell + int2(0, 1), 0, last), 0));
    const float d = heightMap.Load(int3(clamp(cell + int2(1, 1), 0, last), 0));
    return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
}

// x 흙, y 젖은 땅, z 꽃이 필 자리, w 풀이 자라는 정도입니다.
float4 GroundKind(float2 xz)
{
    return kindMap.SampleLevel(linearClampSampler, MapUv(xz), 0.0f);
}

float3 MeadowColor(float2 xz)
{
    return colorMap.SampleLevel(linearClampSampler, MapUv(xz), 0.0f).rgb;
}

// 해가 닿는 정도(sun)와 하늘이 열린 정도(sky)로 칠합니다.
float3 Paint(float3 baseColor, float sun, float sky)
{
    // 그늘의 빛은 푸른 하늘빛에 아래 풀밭에서 튀어 오른 초록빛을 더한 것입니다.
    const float3 light =
        sunColor * sun * 0.74f +
        skyColor * (0.34f + 0.3f * sky) +
        float3(0.2f, 0.22f, 0.1f) * (1.0f - sky) * 0.8f;
    float3 color = baseColor * light;
    // 그늘은 회색이 아니라 서늘한 색으로 기울입니다.
    const float shade = 1.0f - saturate(sun);
    color = lerp(color, color * float3(0.86f, 0.95f, 1.14f), shade * 0.55f);
    return color;
}

// 눈과 그 점 사이의 공기입니다. 멀수록 공기의 색에 묻히고, 해 쪽 공기는 해의 색을 띱니다.
float3 Air(float3 color, float3 worldPosition)
{
    const float3 view = worldPosition - cameraPosition;
    const float cameraDistance = length(view);
    const float amount = 1.0f - exp(-cameraDistance * airDensity);
    const float sunward = pow(max(dot(view / max(cameraDistance, 1e-3f), sunDirection), 0.0f), 6.0f);
    const float3 air = lerp(airColor, sunColor * 0.85f, sunward * 0.3f);
    return lerp(color, air, amount);
}

// 해에서 본 깊이 지도로 3x3칸을 읽어 그림자를 부드럽게 만듭니다.
float SunShadow(float3 worldPosition, float bias)
{
    const float4 light = mul(float4(worldPosition, 1.0f), sunViewProjection);
    // 그림자 맵의 UV는 아래로 갈수록 커지므로 y를 뒤집습니다.
    const float3 p = float3(light.x * 0.5f + 0.5f, 0.5f - light.y * 0.5f, light.z);
    // 그림자 맵 밖은 해가 닿는 것으로 봅니다.
    float visibility = 1.0f;
    [branch]
    if (p.x >= 0.0f && p.x <= 1.0f && p.y >= 0.0f && p.y <= 1.0f && p.z <= 1.0f)
    {
        float litCount = 0.0f;
        [unroll]
        for (int y = -1; y <= 1; ++y)
        {
            [unroll]
            for (int x = -1; x <= 1; ++x)
            {
                const float depth = sunShadowMap.SampleLevel(
                    pointClampSampler,
                    p.xy + float2(x, y) * sunShadowTexel * 1.25f,
                    0.0f);
                litCount += (p.z - bias <= depth) ? 1.0f : 0.0f;
            }
        }

        // 그림자 맵의 가장자리에서는 그림자를 서서히 걷어 경계가 보이지 않게 합니다.
        const float2 edgeDistance = min(p.xy, 1.0f - p.xy);
        const float edge = smoothstep(0.0f, 0.08f, min(edgeDistance.x, edgeDistance.y));
        visibility = lerp(1.0f, litCount / 9.0f, edge);
    }
    return visibility;
}

// 엔진의 그림자 맵을 툰 셰이더(Shader.hlsl의 SampleShadow)와 같은 방법으로 읽습니다.
// 캐릭터가 서 있는 땅에 엔진의 물체와 똑같은 그림자가 생기고, 실험실의 그림자 스위치도 그대로 따릅니다.
// 바이어스는 엔진이 그림자 맵을 그릴 때 이미 넣었고, 초원은 그 맵에 그려지지 않아 스스로 그늘지지 않습니다.
float EngineShadow(float3 worldPosition)
{
    const float3 light = mul(float4(worldPosition, 1.0f), engineShadowMatrix).xyz;
    const float2 uv = light.xy * float2(0.5f, -0.5f) + 0.5f;
    // 엔진의 그림자 맵은 장면의 물체만 담으므로 그 밖은 늘 밝습니다.
    float visibility = 1.0f;
    [branch]
    if (all(uv >= 0.0f) && all(uv <= 1.0f))
    {
        const float depth = saturate(light.z);
        [branch]
        if (engineShadowFilter < 0.5f)
        {
            // PCF를 끄면 한 칸과만 견주어 그림자 맵의 칸 모양이 계단처럼 보입니다.
            const float resolution = 1.0f / engineShadowTexel;
            const int2 texel = clamp((int2)(uv * resolution), 0, (int)resolution - 1);
            visibility = (depth <= engineShadowMap.Load(int3(texel, 0))) ? 1.0f : 0.0f;
        }
        else
        {
            // 두 칸씩 떨어진 열여섯 자리의 평균을 다시 좁혀 툰 그림자처럼 두 단으로 끊습니다.
            float litAmount = 0.0f;
            [unroll]
            for (int y = -3; y <= 3; y += 2)
            {
                [unroll]
                for (int x = -3; x <= 3; x += 2)
                {
                    litAmount += engineShadowMap.SampleCmpLevelZero(
                        shadowCompareSampler,
                        uv + float2(x, y) * engineShadowTexel,
                        depth);
                }
            }
            visibility = smoothstep(0.35f, 0.65f, litAmount / 16.0f);
        }
    }
    return visibility;
}

// 초원의 그림자와 캐릭터의 그림자 중 더 어두운 쪽입니다.
float ShadowAt(float3 worldPosition, float bias)
{
    return min(SunShadow(worldPosition, bias), EngineShadow(worldPosition));
}

// 웹 원본은 화면에 보일 밝기를 그대로 씁니다. sRGB Render Target은 저장할 때 밝기를 올리므로 미리 되돌립니다.
float4 ToTarget(float3 color, float alpha)
{
    const float3 c = saturate(color);
    const float3 low = c / 12.92f;
    const float3 high = pow((c + 0.055f) / 1.055f, 2.4f);
    return float4(c <= 0.04045f ? low : high, alpha);
}

// 바람이 부는 쪽입니다.
float2 WindDirection()
{
    return normalize(wind + 1e-4f);
}

// 같은 타일이 카메라를 따라다니게, 인스턴스를 카메라에 가장 가까운 타일 칸에 놓습니다.
float2 PlaceInTile(float2 offset, float tile)
{
    const float2 camera = cameraPosition.xz;
    const float2 p = offset * tile;
    return p + tile * floor((camera - p) / tile + 0.5f);
}

float4 LoadTuft(uint instanceId)
{
    return asfloat(meadowInstances.Load4(instanceId * 16));
}

// ---------------------------------------------------------------------------
// 땅, 먼 산, 나무 줄기와 바위 : 정점 Buffer와 Index Buffer가 있는 Mesh입니다.
// ---------------------------------------------------------------------------

struct MeshOutput
{
    float4 position : SV_POSITION;
    float3 worldPosition : POSITION;
    float3 normal : NORMAL;
    float4 kind : COLOR;
};

MeshOutput VSMeadowMesh(uint vertexId : SV_VertexID)
{
    const MeadowVertex meadowVertex = meadowVertices[vertexId];
    MeshOutput output;
    output.position = mul(float4(meadowVertex.position, 1.0f), meadowToClip);
    output.worldPosition = meadowVertex.position;
    output.normal = meadowVertex.normal;
    output.kind = meadowVertex.kind;
    return output;
}

float4 PSTerrain(MeshOutput input) : SV_TARGET
{
    const float3 worldPosition = input.worldPosition;
    const float2 xz = worldPosition.xz;
    const float3 normal = normalize(input.normal);
    const float4 kind = GroundKind(xz);

    // 멀리서 본 풀밭의 색입니다. 풀 끝 색에 가깝게 해서 풀이 사라지는 곳이 티 나지 않게 합니다.
    const float3 grass = MeadowColor(xz) * float3(0.86f, 0.88f, 0.8f);
    // 붓질 같은 결입니다.
    const float stroke = ValueNoise(float2(xz.x * 0.45f + xz.y * 0.2f, xz.y * 2.4f - xz.x * 0.3f));
    const float3 earth = float3(0.64f, 0.52f, 0.36f) * (0.9f + 0.2f * ValueNoise(xz * 0.9f));
    const float3 damp = float3(0.46f, 0.43f, 0.32f);

    float3 color = grass;
    // 풀이 덜 자란 곳입니다.
    color = lerp(lerp(earth * 0.92f, grass, 0.45f), color, smoothstep(0.05f, 0.5f, kind.a));
    color = lerp(color, earth, kind.r);
    color = lerp(color, damp, kind.g * 0.85f);
    const float under = smoothstep(0.0f, 0.9f, waterLevel - worldPosition.y);
    color = lerp(color, float3(0.24f, 0.32f, 0.3f), under);
    color *= 0.94f + 0.12f * stroke;

    const float facing = saturate(dot(normal, sunDirection) * 1.2f + 0.3f);
    const float sun = facing * ShadowAt(worldPosition + normal * 0.06f, 0.0005f) * (0.8f + 0.2f * kind.a);
    color = Paint(color, sun, 0.55f + 0.45f * normal.y);
    return ToTarget(Air(color, worldPosition), 1.0f);
}

float4 PSRing(MeshOutput input) : SV_TARGET
{
    const float3 worldPosition = input.worldPosition;
    // 가까운 땅이 덮는 안쪽은 그리지 않습니다.
    if (max(abs(worldPosition.x), abs(worldPosition.z)) < halfSize - 0.6f)
    {
        discard;
    }

    const float2 xz = worldPosition.xz;
    const float3 normal = normalize(input.normal);
    const float n = Fbm(xz * 0.012f);
    float3 color = lerp(float3(0.42f, 0.58f, 0.22f), float3(0.24f, 0.40f, 0.18f), smoothstep(0.35f, 0.7f, n));
    color = lerp(color, float3(0.62f, 0.62f, 0.40f), smoothstep(0.62f, 0.85f, ValueNoise(xz * 0.004f)) * 0.5f);
    // 가파른 곳은 바위, 높고 평평한 곳은 눈입니다.
    const float rock = smoothstep(0.82f, 0.6f, normal.y);
    color = lerp(color, float3(0.55f, 0.53f, 0.58f), rock);
    const float snow =
        smoothstep(200.0f, 250.0f, worldPosition.y + 30.0f * (ValueNoise(xz * 0.02f) - 0.5f)) *
        smoothstep(0.35f, 0.6f, normal.y);
    color = lerp(color, float3(0.97f, 0.97f, 1.0f), snow);
    color *= 0.93f + 0.14f * ValueNoise(float2(xz.x * 0.05f, xz.y * 0.2f));

    const float facing = saturate(dot(normal, sunDirection) * 1.2f + 0.3f);
    const float sun = facing * ShadowAt(worldPosition + normal * 0.2f, 0.001f);
    color = Paint(color, sun, 0.55f + 0.45f * normal.y);
    return ToTarget(Air(color, worldPosition), 1.0f);
}

// 줄기와 바위의 무늬는 3차원 보로노이 세포입니다.
float3 Hash33(float3 p)
{
    p = frac(p * float3(0.1031f, 0.1030f, 0.0973f));
    p += dot(p, p.yxz + 33.33f);
    return frac((p.xxy + p.yxx) * p.zyx);
}

// 가장 가까운 세포와 두 번째로 가까운 세포의 거리 차이(edge)가 작을수록 세포의 경계입니다.
void Voronoi(float3 p, out float edge, out float3 cellId, out float3 cellPosition)
{
    const float3 i = floor(p);
    const float3 f = p - i;
    float nearest = 8.0f;
    float second = 8.0f;
    cellId = i;
    cellPosition = i;
    for (int z = -1; z <= 1; ++z)
    {
        for (int y = -1; y <= 1; ++y)
        {
            for (int x = -1; x <= 1; ++x)
            {
                const float3 g = float3(x, y, z);
                const float3 o = Hash33(i + g);
                const float3 r = g + o - f;
                const float d = dot(r, r);
                if (d < nearest)
                {
                    second = nearest;
                    nearest = d;
                    cellId = i + g;
                    cellPosition = i + g + o;
                }
                else if (d < second)
                {
                    second = d;
                }
            }
        }
    }
    edge = sqrt(second) - sqrt(nearest);
}

float4 PSBark(MeshOutput input) : SV_TARGET
{
    const float3 worldPosition = input.worldPosition;
    const float3 normal = normalize(input.normal);
    const float4 kind = input.kind;
    const bool isBark = kind.x < 0.5f;
    // 나무 껍질은 세로로 길쭉한 세포입니다.
    const float3 stretch = isBark ? float3(1.0f, 0.3f, 1.0f) : float3(1.0f, 1.0f, 1.0f);
    const float3 p = worldPosition * kind.y * stretch + kind.z * 13.0f;

    float edge;
    float3 cellId;
    float3 cellPosition;
    Voronoi(p, edge, cellId, cellPosition);
    const float h = Hash12(cellId.xy + cellId.z * 7.1f);

    float3 baseColor = isBark ? float3(0.40f, 0.30f, 0.22f) : float3(0.71f, 0.69f, 0.65f);
    if (!isBark)
    {
        baseColor = lerp(baseColor, float3(0.66f, 0.6f, 0.52f), step(0.6f, h) * 0.6f);
    }
    baseColor *= 1.0f + (h - 0.5f) * 0.22f;
    // 세포 하나하나가 볼록하게 해를 받습니다.
    const float3 toPosition = p - cellPosition;
    baseColor *= 0.9f + 0.2f * saturate(dot(normalize(toPosition + 1e-4f) / stretch, sunDirection) * 0.5f + 0.5f);
    baseColor *= lerp(0.5f, 1.0f, smoothstep(0.04f, 0.12f, edge));
    const float moss =
        smoothstep(0.45f, 0.85f, normal.y + (ValueNoise(worldPosition.xz * 1.3f) - 0.5f) * 0.7f) * kind.w;
    baseColor = lerp(baseColor, float3(0.40f, 0.50f, 0.20f), moss);
    // 땅에 닿은 아랫부분은 흙빛으로 어둡게 합니다.
    const float foot = 1.0f - smoothstep(0.0f, 0.3f, worldPosition.y - GroundHeight(worldPosition.xz));
    baseColor = lerp(baseColor, float3(0.30f, 0.25f, 0.18f), foot * 0.7f);

    const float facing = saturate(dot(normal, sunDirection) * 0.8f + 0.2f);
    const float sun = facing * ShadowAt(worldPosition + normal * 0.05f, 0.0008f);
    float3 color = Paint(baseColor, sun, 0.5f + 0.5f * normal.y);
    color += float3(0.1f, 0.12f, 0.03f) * max(-normal.y, 0.0f) * 0.5f;
    return ToTarget(Air(color, worldPosition), 1.0f);
}

// ---------------------------------------------------------------------------
// 하늘 : 화면 전체를 덮는 삼각형 하나입니다. 깊이 1.0에 그려 아무것도 없는 곳만 칠합니다.
// ---------------------------------------------------------------------------

struct SkyOutput
{
    float4 position : SV_POSITION;
    float2 ndc : TEXCOORD0;
};

SkyOutput VSSky(uint vertexId : SV_VertexID)
{
    // (-1, -1), (3, -1), (-1, 3)의 삼각형이 화면을 모두 덮습니다.
    const float2 corner = float2((vertexId << 1) & 2, vertexId & 2);
    SkyOutput output;
    output.ndc = corner * 2.0f - 1.0f;
    output.position = float4(output.ndc, 1.0f, 1.0f);
    return output;
}

float4 PSSky(SkyOutput input) : SV_TARGET
{
    // 화면의 이 점이 가장 먼 깊이에서 가리키는 초원의 자리로 바라보는 방향을 얻습니다.
    const float4 farPoint = mul(float4(input.ndc, 1.0f, 1.0f), clipToMeadow);
    const float3 direction = normalize(farPoint.xyz / farPoint.w - cameraPosition);
    const float height = direction.y;

    float3 color = lerp(horizonColor, zenithColor, pow(saturate(height), 0.5f));
    const float sunDot = dot(direction, sunDirection);
    // 해 주변의 빛무리와 지평선의 옅은 안개입니다.
    color += sunColor * 0.32f * pow(max(sunDot, 0.0f), 10.0f);
    color = lerp(color, airColor, (1.0f - smoothstep(0.0f, 0.08f, height)) * 0.6f);

    // 구름 : 하늘을 평면에 펼쳐 놓고 노이즈로 칠합니다. 해 쪽이 밝고 아래가 서늘합니다.
    if (height > 0.0f)
    {
        const float2 uv = direction.xz / (height + 0.1f) * 0.9f + wind * time * 0.0025f;
        const float2 warp = float2(Fbm(uv * 0.7f + 3.0f), Fbm(uv * 0.7f - 5.0f));
        const float n = Fbm(uv * 0.9f + warp * 0.9f);
        const float cover = smoothstep(0.5f, 0.74f, n);
        const float n2 = Fbm(uv * 0.9f + warp * 0.9f + sunDirection.xz * 0.08f);
        const float litAmount = saturate((n - n2) * 5.0f + 0.6f);
        float3 cloud = lerp(float3(0.70f, 0.75f, 0.86f), float3(1.02f, 0.99f, 0.94f), litAmount);
        cloud = lerp(cloud, horizonColor, (1.0f - smoothstep(0.0f, 0.35f, height)) * 0.5f);
        color = lerp(color, cloud, cover * smoothstep(0.0f, 0.18f, height) * 0.95f);
    }

    // 해의 둥근 몸입니다.
    color += float3(1.0f, 0.96f, 0.85f) * smoothstep(0.9994f, 0.9997f, sunDot) * 1.5f;
    return ToTarget(color, 1.0f);
}

// ---------------------------------------------------------------------------
// 여울의 물 : Fluid.hlsl이 얕은 물 입자로 구한 수면 격자와 그 입자를 그립니다.
// ---------------------------------------------------------------------------

// Fluid.hlsl의 FluidSurfacePoint, FluidParticle과 배치가 같습니다.
struct FluidSurfacePoint
{
    float elevation;
    float depth;
    float2 velocity;
    float foam;
    float bed;
    float2 padding;
};

struct FluidParticle
{
    float2 position;
    float2 velocity;
    float depth;
    float bed;
    float foam;
    float neighbors;
};

StructuredBuffer<FluidSurfacePoint> fluidSurface : register(t7);
StructuredBuffer<FluidParticle> fluidParticles : register(t8);

// 이보다 얕은 점은 마른 땅으로 봅니다.
static const float FluidDryDepth = 0.003f;

// 구간의 u 축과 v 축이 초원에서 가리키는 방향(x, z)입니다.
float2 FluidAxisU()
{
    return fluidFrame.zw;
}

float2 FluidAxisV()
{
    return float2(-fluidFrame.w, fluidFrame.z);
}

float2 FluidToMeadow(float2 local)
{
    return fluidFrame.xy + local.x * FluidAxisU() + local.y * FluidAxisV();
}

float2 FluidToLocal(float2 xz)
{
    const float2 offset = xz - fluidFrame.xy;
    return float2(dot(offset, FluidAxisU()), dot(offset, FluidAxisV()));
}

// 물 시뮬레이션이 그리는 구간 안인지입니다. 초원의 넓은 물은 이 안을 비웁니다.
bool IsInFluidSection(float2 xz)
{
    const float2 local = FluidToLocal(xz);
    return fluidHalfSize.x > 0.0f && all(abs(local) < fluidHalfSize);
}

// ---------------------------------------------------------------------------
// 물 : 초원 전체를 덮는 수면 하나입니다. 땅이 수면보다 높은 곳은 버립니다.
// ---------------------------------------------------------------------------

struct WaterOutput
{
    float4 position : SV_POSITION;
    float3 worldPosition : POSITION;
};

WaterOutput VSWater(uint vertexId : SV_VertexID)
{
    const float2 corner = QuadCorners[QuadIndices[vertexId]] * halfSize;
    WaterOutput output;
    output.worldPosition = float3(corner.x, waterLevel, corner.y);
    output.position = mul(float4(output.worldPosition, 1.0f), meadowToClip);
    return output;
}

// 넓은 물의 색과 알파입니다. 물 시뮬레이션 구간의 양 끝도 이 색으로 이어집니다.
float4 MeadowWaterColor(float3 worldPosition, float depth)
{
    const float2 xz = worldPosition.xz;
    const float3 view = normalize(worldPosition - cameraPosition);
    const float2 q = xz * 0.35f + time * float2(0.10f, 0.05f);
    const float3 normal = normalize(float3(
        (ValueNoise(q) - 0.5f) * 0.22f + (ValueNoise(q * 2.3f - time * 0.12f) - 0.5f) * 0.1f,
        1.0f,
        (ValueNoise(q + 7.0f) - 0.5f) * 0.22f));
    const float fresnel = pow(1.0f - max(dot(-view, normal), 0.0f), 4.0f);
    const float3 baseColor = lerp(
        float3(0.38f, 0.56f, 0.47f),
        float3(0.11f, 0.28f, 0.36f),
        smoothstep(0.05f, 1.3f, depth));
    const float3 reflected = reflect(view, normal);
    const float3 sky = lerp(horizonColor, zenithColor, pow(max(reflected.y, 0.0f), 0.6f));
    const float shadow = ShadowAt(worldPosition, 0.001f);

    float3 color = Paint(baseColor, 0.55f * shadow, 1.0f);
    color = lerp(color, sky, 0.25f + 0.55f * fresnel);
    const float streak = smoothstep(0.7f, 0.92f, ValueNoise(float2(
        xz.x * 0.5f + xz.y * 0.3f + time * 0.25f,
        xz.y * 2.0f - xz.x * 0.4f)));
    color += float3(0.9f, 0.95f, 1.0f) * streak * 0.09f * (0.4f + 0.6f * shadow);
    const float glint = pow(max(dot(reflected, sunDirection), 0.0f), 140.0f);
    color += sunColor * glint * 1.6f * shadow;
    // 물가의 밝은 선입니다.
    color = lerp(color, float3(0.86f, 0.9f, 0.84f), (1.0f - smoothstep(0.0f, 0.05f, depth)) * 0.55f);
    const float alpha = lerp(0.55f, 0.95f, smoothstep(0.0f, 0.5f, depth));
    return float4(Air(color, worldPosition), alpha);
}

float4 PSWater(WaterOutput input) : SV_TARGET
{
    const float3 worldPosition = input.worldPosition;
    const float2 xz = worldPosition.xz;
    const float depth = waterLevel - GroundHeight(xz);
    if (depth < 0.0f)
    {
        discard;
    }
    // 먼 패스는 가까운 패스가 그릴 물을 그리지 않습니다. 반투명한 물이 두 번 섞이면 띠가 보입니다.
    if (dot(worldPosition - cameraPosition, cameraForward) < nearestWaterDistance)
    {
        discard;
    }
    // 물 시뮬레이션이 그리는 구간은 비웁니다.
    if (IsInFluidSection(xz))
    {
        discard;
    }
    const float4 water = MeadowWaterColor(worldPosition, depth);
    return ToTarget(water.rgb, water.a);
}

// ---------------------------------------------------------------------------
// 여울의 수면 : 격자의 점을 이어 그립니다. 점마다 깊이, 흐름, 거품을 Compute Shader가 채웠습니다.
// 툰 렌더링에 맞춰 깊이와 빛, 거품을 몇 단계의 색으로 끊어 칠합니다.
// ---------------------------------------------------------------------------

struct FluidSurfaceOutput
{
    float4 position : SV_POSITION;
    float3 worldPosition : POSITION;
    float3 normal : NORMAL;
    // 초원의 (x, z) 방향으로 흐르는 속도입니다.
    float2 flow : FLOW;
    float depth : DEPTH;
    float foam : FOAM;
    // 0은 구간 안, 1은 구간의 u 끝입니다. 1에 가까울수록 초원의 넓은 물과 같아집니다.
    float edge : EDGE;
};

FluidSurfacePoint LoadFluidPoint(int2 cell, uint columns, uint rows)
{
    const int2 clamped = clamp(cell, int2(0, 0), int2((int)columns, (int)rows) - 1);
    return fluidSurface[clamped.y * (int)columns + clamped.x];
}

// 마른 점은 가운데 점의 높이를 빌려, 물가에서 기울기가 바닥을 따라 꺾이지 않게 합니다.
float FluidHeightOr(FluidSurfacePoint p, float fallback)
{
    return p.depth > FluidDryDepth ? p.elevation : fallback;
}

// draw0 = (열 수, 줄 수, 간격, 양 끝을 섞는 너비), draw1 = (구간 좌표의 시작 u, v, 그릴 때 더하는 높이, 구간의 u 길이)
FluidSurfaceOutput VSFluidSurface(uint vertexId : SV_VertexID)
{
    const uint columns = (uint)draw0.x;
    const uint rows = (uint)draw0.y;
    const float spacing = draw0.z;
    const float edgeFade = draw0.w;
    const uint quad = vertexId / 6;
    const float2 corner = QuadCorners[QuadIndices[vertexId % 6]] * 0.5f + 0.5f;
    const int2 cell = int2(quad % (columns - 1), quad / (columns - 1)) + (int2)corner;
    const FluidSurfacePoint p = LoadFluidPoint(cell, columns, rows);
    const float2 local = draw1.xy + float2(cell) * spacing;
    const float2 xz = FluidToMeadow(local);

    const bool isWet = p.depth > FluidDryDepth;
    const float height = isWet ? p.elevation : p.bed;
    const float left = FluidHeightOr(LoadFluidPoint(cell - int2(1, 0), columns, rows), height);
    const float right = FluidHeightOr(LoadFluidPoint(cell + int2(1, 0), columns, rows), height);
    const float back = FluidHeightOr(LoadFluidPoint(cell - int2(0, 1), columns, rows), height);
    const float front = FluidHeightOr(LoadFluidPoint(cell + int2(0, 1), columns, rows), height);
    const float2 slope =
        (right - left) / (2.0f * spacing) * FluidAxisU() +
        (front - back) / (2.0f * spacing) * FluidAxisV();

    // 구간의 u 끝으로 갈수록 초원의 수면 높이와 깊이로 바꿔, 구간 밖의 넓은 물과 이어 붙입니다.
    float edge = 0.0f;
    if (edgeFade > 0.0f)
    {
        const float halfLength = 0.5f * draw1.w;
        edge = smoothstep(halfLength - edgeFade, halfLength, abs(local.x - (draw1.x + halfLength)));
    }
    // 마른 점은 바닥보다 조금 아래에 두고 깊이를 0보다 작게 줍니다. Pixel Shader가 깊이 0에서 물가를 자릅니다.
    float depth = isWet ? p.depth : -0.02f;
    float y = isWet ? p.elevation : p.bed - 0.02f;
    if (edge > 0.0f)
    {
        const float meadowDepth = waterLevel - GroundHeight(xz);
        depth = lerp(depth, meadowDepth, edge);
        y = lerp(y, meadowDepth > 0.0f ? waterLevel : y, edge);
    }

    FluidSurfaceOutput output;
    output.worldPosition = float3(xz.x, y + draw1.z, xz.y);
    output.position = mul(float4(output.worldPosition, 1.0f), meadowToClip);
    output.normal = normalize(float3(-slope.x * (1.0f - edge), 1.0f, -slope.y * (1.0f - edge)));
    output.flow = (p.velocity.x * FluidAxisU() + p.velocity.y * FluidAxisV()) * (1.0f - edge);
    output.depth = depth;
    output.foam = p.foam * (1.0f - edge);
    output.edge = edge;
    return output;
}

// 흐름을 따라 떠내려가는 노이즈입니다. 두 겹을 반 박자 어긋나게 섞어, 한 겹이 너무 늘어나기 전에 다른 겹으로 넘깁니다(Flow Map).
float FlowingNoise(float2 xz, float2 flow, float scale, float period)
{
    const float phase = frac(time / period);
    const float other = frac(time / period + 0.5f);
    const float weight = abs(phase * 2.0f - 1.0f);
    const float first = ValueNoise((xz - flow * phase * period) * scale);
    const float second = ValueNoise((xz - flow * other * period) * scale + 0.5f);
    return lerp(first, second, weight);
}

float4 PSFluidSurface(FluidSurfaceOutput input) : SV_TARGET
{
    const float3 worldPosition = input.worldPosition;
    const float depth = input.depth;
    if (depth <= 0.0f)
    {
        discard;
    }
    // 먼 패스는 가까운 패스가 그릴 물을 그리지 않습니다.
    if (dot(worldPosition - cameraPosition, cameraForward) < nearestWaterDistance)
    {
        discard;
    }

    const float2 xz = worldPosition.xz;
    const float2 flow = input.flow;
    const float speed = length(flow);

    // 흐름을 따라 흘러가는 잔물결로 노멀을 살짝 흔듭니다.
    const float rippleU = FlowingNoise(xz, flow, 1.7f, 1.6f);
    const float rippleV = FlowingNoise(xz + 3.1f, flow, 1.7f, 1.6f);
    const float3 normal = normalize(input.normal + float3(rippleU - 0.5f, 0.0f, rippleV - 0.5f) * 0.16f);
    const float3 view = normalize(worldPosition - cameraPosition);
    const float3 reflected = reflect(view, normal);

    // 툰 셰이딩 : 깊이를 얕은 곳, 중간, 깊은 곳의 세 색으로 끊습니다.
    const float3 shallowColor = float3(0.46f, 0.70f, 0.60f);
    const float3 middleColor = float3(0.24f, 0.50f, 0.54f);
    const float3 deepColor = float3(0.12f, 0.30f, 0.39f);
    float3 color = lerp(shallowColor, middleColor, smoothstep(0.09f, 0.11f, depth));
    color = lerp(color, deepColor, smoothstep(0.34f, 0.37f, depth));

    // 해와 그림자도 두 단계로 끊습니다.
    const float shadow = ShadowAt(worldPosition, 0.001f);
    const float lit = smoothstep(0.45f, 0.55f, shadow);
    color = Paint(color, lerp(0.3f, 0.6f, lit), 1.0f);

    // 비스듬히 볼수록 하늘이 비칩니다. 이것도 두 단계로 끊습니다.
    const float fresnel = pow(1.0f - max(dot(-view, normal), 0.0f), 4.0f);
    const float3 sky = lerp(horizonColor, zenithColor, pow(max(reflected.y, 0.0f), 0.6f));
    color = lerp(color, sky, lerp(0.22f, 0.5f, smoothstep(0.32f, 0.36f, fresnel)));

    // 해가 비친 자리는 가장자리가 또렷한 흰 점으로 그립니다.
    const float glint = smoothstep(0.986f, 0.99f, dot(reflected, sunDirection));
    color = lerp(color, float3(1.0f, 0.99f, 0.94f), glint * lit);

    // 빠른 물 위의 흰 줄무늬입니다. 흐름을 따라 길게 늘인 노이즈를 거품의 양으로 끊습니다.
    const float2 along = speed > 1e-3f ? flow / speed : float2(1.0f, 0.0f);
    const float2 stretched = float2(dot(xz, along) * 0.6f, dot(xz, float2(-along.y, along.x)) * 2.4f);
    const float streak = FlowingNoise(stretched, float2(speed * 0.6f, 0.0f), 1.6f, 1.2f);
    // 흐르는 물 위의 밝은 줄입니다. 늘인 노이즈의 높은 곳만 끊어 그려, 물이 어느 쪽으로 얼마나 빨리 가는지 보입니다.
    const float lineMask = smoothstep(0.78f, 0.81f, streak) * smoothstep(0.2f, 0.55f, speed);
    color = lerp(color, color * 1.2f + 0.07f, lineMask);

    // 거품이 많을수록 줄무늬의 문턱을 낮춰 하얀 곳을 넓힙니다. 가장 많아도 20%는 물빛으로 남깁니다.
    const float coverage = 0.8f * saturate(input.foam);
    const float foamMask = smoothstep(0.98f - coverage, 1.02f - coverage, streak);
    color = lerp(color, float3(0.92f, 0.97f, 0.96f), foamMask * 0.9f);

    // 물가의 흰 선입니다.
    const float shore = 1.0f - smoothstep(0.018f, 0.026f, depth);
    color = lerp(color, float3(0.88f, 0.94f, 0.9f), shore * 0.8f);
    const float alpha = max(lerp(0.62f, 0.94f, smoothstep(0.0f, 0.35f, depth)), max(foamMask, shore) * 0.9f);

    float4 result = float4(Air(color, worldPosition), alpha);
    if (input.edge > 0.0f)
    {
        result = lerp(result, MeadowWaterColor(worldPosition, depth), input.edge);
    }
    return ToTarget(result.rgb, result.a);
}

// ---------------------------------------------------------------------------
// 여울의 입자 : 입자 하나를 카메라를 보는 작은 원으로 그립니다. 느린 입자는 파랗고 빠를수록 희며, 거품은 노랗습니다.
// ---------------------------------------------------------------------------

struct FluidParticleOutput
{
    float4 position : SV_POSITION;
    float3 worldPosition : POSITION;
    float2 corner : CORNER;
    float3 color : COLOR;
};

// draw0 = (점의 반지름, 그릴 때 더하는 높이, 0, 0)
FluidParticleOutput VSFluidParticle(uint vertexId : SV_VertexID, uint instanceId : SV_InstanceID)
{
    const FluidParticle particle = fluidParticles[instanceId];
    const float2 corner = QuadCorners[QuadIndices[vertexId]];
    const float2 xz = FluidToMeadow(particle.position);
    const float3 center = float3(xz.x, particle.bed + particle.depth + draw0.y, xz.y);

    FluidParticleOutput output;
    output.worldPosition = center + (cameraRight * corner.x + cameraUp * corner.y) * draw0.x;
    output.position = mul(float4(output.worldPosition, 1.0f), meadowToClip);
    output.corner = corner;
    const float speed = length(particle.velocity);
    float3 color = lerp(float3(0.1f, 0.3f, 0.75f), float3(0.85f, 0.95f, 1.0f), saturate(speed / 1.2f));
    output.color = lerp(color, float3(1.0f, 0.82f, 0.25f), saturate(particle.foam));
    return output;
}

float4 PSFluidParticle(FluidParticleOutput input) : SV_TARGET
{
    const float reach = dot(input.corner, input.corner);
    if (reach > 1.0f)
    {
        discard;
    }
    if (dot(input.worldPosition - cameraPosition, cameraForward) < nearestWaterDistance)
    {
        discard;
    }
    const float3 color = input.color * (0.7f + 0.3f * (1.0f - reach));
    return ToTarget(Air(color, input.worldPosition), 1.0f);
}


// ---------------------------------------------------------------------------
// 풀 : 풀잎 하나는 정점 9개, 삼각형 7개입니다. 인스턴스마다 자리와 모양이 다릅니다.
// ---------------------------------------------------------------------------

// x는 풀잎의 왼쪽(-1)과 오른쪽(1), y는 뿌리(0)에서 끝(1)까지의 높이입니다.
static const float2 BladeCorners[9] =
{
    float2(-1.0f, 0.0f), float2(1.0f, 0.0f),
    float2(-1.0f, 0.25f), float2(1.0f, 0.25f),
    float2(-1.0f, 0.5f), float2(1.0f, 0.5f),
    float2(-1.0f, 0.75f), float2(1.0f, 0.75f),
    float2(0.0f, 1.0f)
};

struct GrassOutput
{
    float4 position : SV_POSITION;
    float3 worldPosition : POSITION;
    float3 color : COLOR;
    float height : TEXCOORD0;
};

GrassOutput VSGrass(uint vertexId : SV_VertexID, uint instanceId : SV_InstanceID)
{
    GrassOutput output;
    output.position = HiddenPosition;
    output.worldPosition = float3(0.0f, 0.0f, 0.0f);
    output.color = float3(0.0f, 0.0f, 0.0f);
    output.height = 0.0f;

    const float tile = draw0.x;
    const float2 blade = BladeCorners[vertexId];
    const float4 tuft = LoadTuft(instanceId);
    const float2 camera = cameraPosition.xz;
    const float2 xz = PlaceInTile(tuft.xy, tile);
    const float r1 = tuft.z;
    const float r2 = tuft.w;
    const float cameraDistance = length(xz - camera);
    // 멀리서는 사라지고, 먼 풀은 가까운 풀이 덮는 안쪽을 비워 둡니다.
    const float fadeOut = lerp(draw0.y, draw0.z, r1);
    const float fadeIn = draw0.w * (0.8f + 0.4f * r2);
    if (cameraDistance >= fadeOut ||
        cameraDistance <= fadeIn ||
        max(abs(xz.x), abs(xz.y)) >= halfSize - 1.0f)
    {
        return output;
    }

    const float4 kind = GroundKind(xz);
    const float grow = kind.a;
    if (r1 >= grow * 1.1f - 0.02f)
    {
        return output;
    }

    const float groundY = GroundHeight(xz);
    float height = draw1.y * (0.55f + 0.7f * r2) * (0.45f + 0.55f * grow);
    height *= 1.0f - 0.3f * smoothstep(fadeOut * 0.8f, fadeOut, cameraDistance);
    const float t = blade.y;

    // 바람 : 큰 돌풍이 풀밭을 쓸고 지나가고, 풀잎마다 조금씩 떨립니다.
    const float2 windDirection = WindDirection();
    float gust = ValueNoise(xz * 0.045f - windDirection * time * 1.1f);
    gust = gust * gust * 1.7f;
    const float flutter = sin(time * 2.6f + r1 * 31.0f + dot(xz, float2(0.37f, 0.23f))) * 0.07f;
    const float2 lean = float2(cos(r1 * 40.0f), sin(r1 * 40.0f)) * (0.12f + 0.22f * r2);
    float2 bend = lean + windDirection * (0.12f + gust * 0.7f) * length(wind) + flutter * windDirection.yx;
    const float bendLength = length(bend);
    if (bendLength > 1.15f)
    {
        bend *= 1.15f / bendLength;
    }
    const float2 offset = bend * height * t * t;
    const float y = height * t * (1.0f - 0.32f * dot(bend, bend) * t);

    // 풀잎은 카메라 쪽으로 넓은 면을 보이되, 저마다 조금씩 다른 방향을 봅니다.
    const float2 toCamera = (camera - xz) / max(cameraDistance, 1e-3f);
    const float2 across = float2(-toCamera.y, toCamera.x);
    const float angle = r2 * 6.2831f;
    float2 random = float2(cos(angle), sin(angle));
    random *= sign(dot(random, across) + 1e-3f);
    const float2 widthDirection = normalize(lerp(random, across, 0.72f));
    const float halfWidth =
        draw1.x * (0.7f + 0.6f * r1) * (1.0f + cameraDistance * draw1.z) * pow(1.0f - t, 0.85f);

    output.worldPosition = float3(
        xz.x + offset.x + widthDirection.x * halfWidth * blade.x,
        groundY + y,
        xz.y + offset.y + widthDirection.y * halfWidth * blade.x);
    output.height = t;
    output.color = MeadowColor(xz) * (0.86f + 0.28f * r1);
    output.position = mul(float4(output.worldPosition, 1.0f), meadowToClip);
    return output;
}

float4 PSGrass(GrassOutput input) : SV_TARGET
{
    const float3 worldPosition = input.worldPosition;
    const float t = input.height;
    const float3 root = input.color * float3(0.5f, 0.58f, 0.52f);
    const float3 tip = input.color * float3(1.06f, 1.02f, 0.9f) + float3(0.035f, 0.03f, 0.0f);
    float3 color = lerp(root, tip, smoothstep(0.0f, 1.0f, t));

    const float shadow = ShadowAt(worldPosition, 0.0006f);
    const float facing = saturate(sunDirection.y * 1.2f + 0.3f);
    const float sun = (0.6f + 0.4f * t) * facing * shadow;
    // 해를 마주 보면 풀잎 끝이 빛을 머금어 환해집니다.
    const float3 view = normalize(worldPosition - cameraPosition);
    const float back = pow(max(dot(view, sunDirection), 0.0f), 3.0f) * t * shadow;
    color = Paint(color, sun, 0.4f + 0.6f * t);
    color += sunColor * float3(0.85f, 1.0f, 0.35f) * back * 0.32f;
    return ToTarget(Air(color, worldPosition), 1.0f);
}

// ---------------------------------------------------------------------------
// 꽃 : 줄기 사각형 하나와 꽃송이 사각형 하나입니다. 꽃송이의 모양은 Pixel Shader가 그립니다.
// ---------------------------------------------------------------------------

// xy는 사각형의 모서리, z는 줄기(0)와 꽃송이(1)입니다.
static const float3 FlowerCorners[8] =
{
    float3(-1.0f, -1.0f, 0.0f), float3(1.0f, -1.0f, 0.0f), float3(1.0f, 1.0f, 0.0f), float3(-1.0f, 1.0f, 0.0f),
    float3(-1.0f, -1.0f, 1.0f), float3(1.0f, -1.0f, 1.0f), float3(1.0f, 1.0f, 1.0f), float3(-1.0f, 1.0f, 1.0f)
};
static const uint FlowerIndices[12] = { 0, 1, 2, 0, 2, 3, 4, 5, 6, 4, 6, 7 };

struct FlowerOutput
{
    float4 position : SV_POSITION;
    float3 worldPosition : POSITION;
    float2 uv : TEXCOORD0;
    // x 줄기인지 꽃송이인지, y 꽃의 종류, z 씨앗입니다.
    float3 info : TEXCOORD1;
};

FlowerOutput VSFlower(uint vertexId : SV_VertexID, uint instanceId : SV_InstanceID)
{
    FlowerOutput output;
    output.position = HiddenPosition;
    output.worldPosition = float3(0.0f, 0.0f, 0.0f);
    output.uv = float2(0.0f, 0.0f);
    output.info = float3(0.0f, 0.0f, 0.0f);

    const float3 corner = FlowerCorners[FlowerIndices[vertexId]];
    const float4 tuft = LoadTuft(instanceId);
    const float2 xz = PlaceInTile(tuft.xy, draw0.x);
    const float r1 = tuft.z;
    const float r2 = tuft.w;
    const float cameraDistance = length(xz - cameraPosition.xz);
    if (cameraDistance >= lerp(draw0.y, draw0.z, r1) || max(abs(xz.x), abs(xz.y)) >= halfSize - 1.0f)
    {
        return output;
    }
    const float4 kind = GroundKind(xz);
    if (r1 >= kind.b * 0.95f || kind.a <= 0.2f)
    {
        return output;
    }

    // 꽃의 종류는 넓은 얼룩을 따라 모여 핍니다.
    const float drift = ValueNoise(xz * 0.045f + 31.0f);
    const float flowerKind = floor(frac(drift * 3.7f + r2 * 0.35f) * 4.0f);
    const float groundY = GroundHeight(xz);
    const float stemHeight = 0.28f + 0.3f * r2 + (flowerKind == 2.0f ? 0.12f : 0.0f);
    const float2 windDirection = WindDirection();
    const float gust = ValueNoise(xz * 0.045f - windDirection * time * 1.1f);
    const float2 bend =
        windDirection * (0.1f + gust * gust) * 0.5f * length(wind) +
        float2(sin(time * 2.0f + r1 * 20.0f), 0.0f) * 0.05f;
    const float3 top = float3(
        xz.x + bend.x * stemHeight,
        groundY + stemHeight * (1.0f - 0.3f * dot(bend, bend)),
        xz.y + bend.y * stemHeight);

    float3 worldPosition;
    if (corner.z < 0.5f)
    {
        // 줄기는 뿌리에서 꽃송이까지 휘어지는 가는 띠입니다.
        const float t = corner.y * 0.5f + 0.5f;
        const float3 base = float3(xz.x, groundY, xz.y);
        const float3 along = lerp(base, top, t) + float3(bend.x, 0.0f, bend.y) * stemHeight * (t * t - t) * 0.6f;
        worldPosition = along + cameraRight * corner.x * 0.012f;
    }
    else
    {
        const float size = (flowerKind == 2.0f ? 0.11f : 0.075f) * (0.8f + 0.4f * r1);
        worldPosition = top + (cameraRight * corner.x + cameraUp * corner.y) * size + cameraUp * size * 0.3f;
    }

    output.worldPosition = worldPosition;
    output.uv = corner.xy;
    output.info = float3(corner.z, flowerKind, r1);
    output.position = mul(float4(worldPosition, 1.0f), meadowToClip);
    return output;
}

float4 PSFlower(FlowerOutput input) : SV_TARGET
{
    const float2 uv = input.uv;
    const float flowerKind = input.info.y;
    const float seed = input.info.z;
    float3 color;
    float alpha = 1.0f;
    if (input.info.x < 0.5f)
    {
        color = float3(0.26f, 0.42f, 0.16f);
    }
    else
    {
        const float r = length(uv);
        const float angle = atan2(uv.y, uv.x) + seed * 6.0f;
        if (flowerKind < 0.5f)
        {
            // 데이지 : 흰 꽃잎과 노란 가운데입니다.
            const float edge = 0.55f + 0.45f * pow(abs(cos(angle * 5.5f)), 0.7f);
            alpha = 1.0f - smoothstep(edge * 0.92f, edge, r);
            color = r < 0.3f ? float3(0.98f, 0.78f, 0.18f) : float3(0.98f, 0.97f, 0.93f);
        }
        else if (flowerKind < 1.5f)
        {
            // 미나리아재비 : 둥근 노란 꽃잎 다섯 장입니다.
            const float edge = 0.72f + 0.28f * cos(angle * 5.0f);
            alpha = 1.0f - smoothstep(edge * 0.9f, edge, r);
            color = lerp(float3(1.0f, 0.86f, 0.16f), float3(0.95f, 0.62f, 0.08f), smoothstep(0.35f, 0.0f, r));
        }
        else if (flowerKind < 2.5f)
        {
            // 작은 보라 꽃 여러 송이가 모인 다발입니다.
            float mask = 0.0f;
            [unroll]
            for (int index = 0; index < 6; ++index)
            {
                const float fi = (float)index;
                const float2 o =
                    float2(cos(fi * 2.4f + seed * 9.0f), sin(fi * 2.4f + seed * 9.0f)) *
                    (0.2f + 0.32f * frac(fi * 0.618f));
                mask = max(mask, 1.0f - smoothstep(0.24f, 0.32f, length(uv - o)));
            }
            alpha = mask;
            color = lerp(float3(0.52f, 0.42f, 0.86f), float3(0.36f, 0.48f, 0.95f), step(0.5f, frac(seed * 7.0f)));
        }
        else
        {
            // 분홍 꽃 : 가장자리가 물결칩니다.
            const float edge = 0.78f + 0.1f * sin(angle * 9.0f) + 0.06f * sin(angle * 17.0f);
            alpha = 1.0f - smoothstep(edge - 0.1f, edge, r);
            color = lerp(float3(0.96f, 0.62f, 0.76f), float3(0.85f, 0.42f, 0.6f), r);
        }
    }
    if (alpha < 0.05f)
    {
        discard;
    }

    const float shadow = ShadowAt(input.worldPosition, 0.0006f);
    color = Paint(color, 0.85f * shadow * saturate(sunDirection.y * 1.2f + 0.3f), 0.9f);
    // 알파는 Alpha to Coverage가 MSAA 표본 중 몇 개를 칠할지로 바꿉니다.
    return ToTarget(Air(color, input.worldPosition), alpha);
}

// ---------------------------------------------------------------------------
// 잎 : 잎 덩어리 하나가 카메라를 보는 사각형 하나입니다. 잎의 모양은 Pixel Shader가 그립니다.
// ---------------------------------------------------------------------------

struct LeafOutput
{
    float4 position : SV_POSITION;
    float3 worldPosition : POSITION;
    float3 normal : NORMAL;
    float3 color : COLOR;
    float2 uv : TEXCOORD0;
    // x 잎의 종류(0 넓은 잎, 1 솔잎, 2 덩어리), y 씨앗, z 밝기, w 나무 안쪽인지입니다.
    float4 info : TEXCOORD1;
};

LeafOutput VSLeaf(uint vertexId : SV_VertexID, uint instanceId : SV_InstanceID)
{
    // MeadowPlants.h의 MeadowLeafInstance와 같은 순서로 16바이트씩 네 묶음입니다.
    const uint address = instanceId * 64;
    const float4 positionSize = asfloat(meadowInstances.Load4(address));
    const float4 directionInner = asfloat(meadowInstances.Load4(address + 16));
    const float4 kindSeedToneSway = asfloat(meadowInstances.Load4(address + 32));
    const float3 leafColor = asfloat(meadowInstances.Load3(address + 48));
    const float2 corner = QuadCorners[QuadIndices[vertexId]];

    float3 p = positionSize.xyz;
    const float sway = kindSeedToneSway.w;
    const float seed = kindSeedToneSway.y;
    // 바람에 나무 전체가 흔들리고, 잎마다 따로 떨립니다.
    const float gust = ValueNoise(p.xz * 0.03f - WindDirection() * time * 0.7f);
    const float phase = dot(p.xz, float2(0.21f, 0.17f));
    p += float3(wind.x, 0.0f, wind.y) * (0.1f + 0.32f * gust) * sway * (0.65f + 0.35f * sin(time * 1.2f + phase));
    p += float3(
        sin(time * 3.1f + seed * 40.0f),
        cos(time * 2.7f + seed * 30.0f),
        sin(time * 2.3f + seed * 17.0f)) * 0.03f * sway;

    // 덜 그린 잎만큼 넓은 잎과 솔잎을 크게 그려 빈틈을 메웁니다.
    const float size = positionSize.w * (kindSeedToneSway.x < 1.5f ? leafScale : 1.0f);
    const float angle = seed * 6.2831f;
    const float2 turned = float2(
        cos(angle) * corner.x - sin(angle) * corner.y,
        sin(angle) * corner.x + cos(angle) * corner.y);
    const float3 worldPosition = p + (cameraRight * turned.x + cameraUp * turned.y) * size;

    LeafOutput output;
    output.position = mul(float4(worldPosition, 1.0f), meadowToClip);
    output.worldPosition = worldPosition;
    output.normal = directionInner.xyz;
    output.color = leafColor;
    output.uv = corner;
    output.info = float4(kindSeedToneSway.x, seed, kindSeedToneSway.z, directionInner.w);
    return output;
}

// 넓은 잎 4~7장이 가운데에서 바깥으로 뻗은 모양입니다.
float LeafMark(float2 uv, float seed)
{
    const float count = 4.0f + floor(frac(seed * 7.13f) * 4.0f);
    float mask = 0.0f;
    for (int index = 0; index < 7; ++index)
    {
        const float fi = (float)index;
        if (fi >= count)
        {
            break;
        }
        const float angle = fi / count * 6.2831f + frac(seed * 13.7f + fi * 0.37f) * 0.9f;
        const float2 d = float2(cos(angle), sin(angle));
        const float leafLength = 0.55f + 0.4f * frac(seed * 3.3f + fi * 0.61f);
        float2 q = float2(dot(uv, float2(-d.y, d.x)), dot(uv, d) - leafLength * 0.5f - 0.06f);
        q.x += 0.1f * q.y * q.y;
        const float width = 0.21f * (1.0f - pow(min(abs(q.y) / (leafLength * 0.5f), 1.0f), 2.0f));
        const float leaf =
            (1.0f - smoothstep(width - 0.035f, width + 0.02f, abs(q.x))) *
            step(abs(q.y), leafLength * 0.5f);
        mask = max(mask, leaf);
    }
    return mask;
}

// 가운데 가지에 솔잎이 양쪽으로 비스듬히 난 모양입니다.
float NeedleMark(float2 uv)
{
    float mask = (1.0f - smoothstep(0.03f, 0.06f, abs(uv.x))) * step(abs(uv.y), 0.85f);
    for (int index = 0; index < 8; ++index)
    {
        const float y = -0.75f + (float)index * 0.2f;
        for (int side = 0; side < 2; ++side)
        {
            const float2 d = normalize(float2((float)side * 2.0f - 1.0f, 0.75f));
            const float2 q = uv - float2(0.0f, y);
            const float t = clamp(dot(q, d), 0.0f, 0.62f);
            mask = max(mask, 1.0f - smoothstep(0.045f, 0.075f, length(q - d * t)));
        }
    }
    return mask;
}

// 가장자리가 울퉁불퉁한 둥근 덩어리입니다. 먼 숲과 나무 안쪽을 메웁니다.
float SoftMark(float2 uv, float seed)
{
    const float r = length(uv);
    const float angle = atan2(uv.y, uv.x);
    const float edge = 0.8f + 0.1f * sin(angle * 5.0f + seed * 20.0f) + 0.07f * sin(angle * 11.0f + seed * 7.0f);
    return 1.0f - smoothstep(edge - 0.04f, edge + 0.01f, r);
}

float LeafShape(float2 uv, float4 info)
{
    float shape;
    if (info.x < 0.5f)
    {
        shape = LeafMark(uv, info.y);
    }
    else if (info.x < 1.5f)
    {
        shape = NeedleMark(uv);
    }
    else
    {
        shape = SoftMark(uv, info.y);
    }
    return shape;
}

float4 PSLeaf(LeafOutput input) : SV_TARGET
{
    const float alpha = LeafShape(input.uv, input.info);
    if (alpha < 0.08f)
    {
        discard;
    }

    const float3 worldPosition = input.worldPosition;
    const float3 normal = normalize(input.normal);
    const float inner = input.info.w;
    // 잎의 노멀은 나무 가운데에서 바깥을 향합니다. 나무 안쪽 잎은 어둡습니다.
    const float facing = saturate(dot(normal, sunDirection) * 0.65f + 0.42f);
    const float shadow = ShadowAt(worldPosition + normal * 0.3f, 0.0012f);
    const float sun = facing * shadow * smoothstep(0.0f, 0.6f, inner + 0.15f);
    float3 baseColor = input.color * (1.0f + input.info.z * 0.2f);
    if (input.info.x > 1.5f)
    {
        baseColor *= 0.78f;
    }
    baseColor *= lerp(0.55f, 1.0f, inner);
    float3 color = Paint(baseColor, sun, lerp(0.25f, 1.0f, inner) * (0.6f + 0.4f * max(normal.y, 0.0f)));
    // 해를 마주 보면 잎이 빛을 머금습니다.
    const float3 view = normalize(worldPosition - cameraPosition);
    const float back = pow(max(dot(view, sunDirection), 0.0f), 4.0f) * inner * shadow;
    color += float3(0.55f, 0.72f, 0.2f) * back * 0.4f;
    return ToTarget(Air(color, worldPosition), alpha);
}

// 그림자 패스의 잎은 모양 안쪽만 깊이를 씁니다.
void PSLeafShadow(LeafOutput input)
{
    if (LeafShape(input.uv, input.info) < 0.5f)
    {
        discard;
    }
}

// ---------------------------------------------------------------------------
// 벽돌 : 망루와 오두막의 돌, 판자, 기와, 유리창을 상자 하나로 그립니다.
// ---------------------------------------------------------------------------

// 상자의 여섯 면입니다. u x v = 노멀이라 바깥에서 보면 모서리가 반시계 방향으로 돕니다.
static const float3 BoxNormals[6] =
{
    float3(1.0f, 0.0f, 0.0f), float3(-1.0f, 0.0f, 0.0f),
    float3(0.0f, 1.0f, 0.0f), float3(0.0f, -1.0f, 0.0f),
    float3(0.0f, 0.0f, 1.0f), float3(0.0f, 0.0f, -1.0f)
};
static const float3 BoxU[6] =
{
    float3(0.0f, 0.0f, -1.0f), float3(0.0f, 0.0f, 1.0f),
    float3(1.0f, 0.0f, 0.0f), float3(1.0f, 0.0f, 0.0f),
    float3(1.0f, 0.0f, 0.0f), float3(-1.0f, 0.0f, 0.0f)
};
static const float3 BoxV[6] =
{
    float3(0.0f, 1.0f, 0.0f), float3(0.0f, 1.0f, 0.0f),
    float3(0.0f, 0.0f, -1.0f), float3(0.0f, 0.0f, 1.0f),
    float3(0.0f, 1.0f, 0.0f), float3(0.0f, 1.0f, 0.0f)
};

struct BrickOutput
{
    float4 position : SV_POSITION;
    float3 worldPosition : POSITION;
    float3 normal : NORMAL;
    float3 local : TEXCOORD0;
    float3 size : TEXCOORD1;
    // rgb 색, w 재질(0 돌, 1 나무, 2 기와, 3 유리창)입니다.
    float4 color : COLOR;
};

// 웹 원본과 같이 z축, x축, y축 순서로 돌립니다.
float3 RotateBrick(float3 v, float3 rotation)
{
    float c = cos(rotation.z);
    float s = sin(rotation.z);
    v = float3(c * v.x - s * v.y, s * v.x + c * v.y, v.z);
    c = cos(rotation.y);
    s = sin(rotation.y);
    v = float3(v.x, c * v.y - s * v.z, s * v.y + c * v.z);
    c = cos(rotation.x);
    s = sin(rotation.x);
    return float3(c * v.x + s * v.z, v.y, -s * v.x + c * v.z);
}

BrickOutput VSBrick(uint vertexId : SV_VertexID, uint instanceId : SV_InstanceID)
{
    // MeadowBuildings.h의 MeadowBrickInstance와 같은 52바이트입니다.
    const uint address = instanceId * 52;
    const float3 position = asfloat(meadowInstances.Load3(address));
    const float3 rotation = asfloat(meadowInstances.Load3(address + 12));
    const float3 size = asfloat(meadowInstances.Load3(address + 24));
    const float4 color = asfloat(meadowInstances.Load4(address + 36));

    const uint face = vertexId / 6;
    const float2 corner = QuadCorners[QuadIndices[vertexId % 6]];
    const float3 local = 0.5f * (BoxNormals[face] + BoxU[face] * corner.x + BoxV[face] * corner.y);

    BrickOutput output;
    output.worldPosition = position + RotateBrick(local * size, rotation);
    output.normal = RotateBrick(BoxNormals[face], rotation);
    output.local = local;
    output.size = size;
    output.color = color;
    output.position = mul(float4(output.worldPosition, 1.0f), meadowToClip);
    return output;
}

float4 PSBrick(BrickOutput input) : SV_TARGET
{
    const float3 worldPosition = input.worldPosition;
    const float3 normal = normalize(input.normal);
    const float3 local = input.local;
    const float3 size = input.size;
    // 이 픽셀이 있는 면에서 가장 가까운 모서리까지의 거리입니다. 모서리를 어둡게 해 벽돌이 하나씩 보입니다.
    const float3 m = (0.5f - abs(local)) * size;
    float edge;
    if (m.x <= m.y && m.x <= m.z)
    {
        edge = min(m.y, m.z);
    }
    else if (m.y <= m.z)
    {
        edge = min(m.x, m.z);
    }
    else
    {
        edge = min(m.x, m.y);
    }
    const float material = input.color.w;
    float3 baseColor = input.color.rgb;
    const float2 facePosition = (m.x <= m.y && m.x <= m.z)
        ? local.yz * size.yz
        : (m.y <= m.z ? local.xz * size.xz : local.xy * size.xy);
    const float seed = Hash12(floor(worldPosition.xz * 3.0f) + worldPosition.y);
    if (material < 0.5f)
    {
        // 돌 : 얼룩과 깎인 모서리입니다.
        baseColor *= 0.93f + 0.14f * ValueNoise(facePosition * 1.6f + seed * 20.0f);
        baseColor *= lerp(0.62f, 1.0f, smoothstep(0.0f, 0.045f, edge));
    }
    else if (material < 1.5f)
    {
        // 나무 : 나뭇결입니다.
        baseColor *= 0.9f + 0.1f * sin(facePosition.y * 40.0f + ValueNoise(facePosition * 3.0f) * 6.0f);
        baseColor *= lerp(0.7f, 1.0f, smoothstep(0.0f, 0.02f, edge));
    }
    else if (material < 2.5f)
    {
        // 기와입니다.
        baseColor *= lerp(0.65f, 1.0f, smoothstep(0.0f, 0.04f, edge));
    }
    else
    {
        // 유리창은 하늘을 비춥니다.
        baseColor = lerp(baseColor, skyColor * 0.5f, 0.3f);
    }

    const float facing = saturate(dot(normal, sunDirection) * 0.85f + 0.15f);
    const float sun = facing * ShadowAt(worldPosition + normal * 0.04f, 0.0006f);
    float3 color = Paint(baseColor, sun, 0.5f + 0.5f * normal.y);
    const float foot = 1.0f - smoothstep(0.0f, 0.35f, worldPosition.y - GroundHeight(worldPosition.xz));
    color = lerp(color, color * float3(0.7f, 0.68f, 0.55f), foot * 0.6f);
    return ToTarget(Air(color, worldPosition), 1.0f);
}

// ---------------------------------------------------------------------------
// 깃발 : 망루 꼭대기에서 바람에 펄럭이는 16x6칸의 천입니다.
// ---------------------------------------------------------------------------

static const uint FlagColumns = 16;
static const uint FlagRows = 6;
// 칸 하나의 두 삼각형이 쓰는 모서리입니다. (열, 행)만큼 옮깁니다.
static const float2 FlagCellCorners[6] =
{
    float2(0.0f, 0.0f), float2(0.0f, 1.0f), float2(1.0f, 0.0f),
    float2(0.0f, 1.0f), float2(1.0f, 1.0f), float2(1.0f, 0.0f)
};

struct FlagOutput
{
    float4 position : SV_POSITION;
    float3 worldPosition : POSITION;
    float2 uv : TEXCOORD0;
    float shade : TEXCOORD1;
};

FlagOutput VSFlag(uint vertexId : SV_VertexID)
{
    const uint cell = vertexId / 6;
    const float2 grid = float2(cell % FlagColumns, cell / FlagColumns) + FlagCellCorners[vertexId % 6];
    // 가로 1.7m, 세로 1m입니다. 깃대 쪽 끝(u = 0)은 붙어 있고 바깥쪽 끝이 크게 흔들립니다.
    const float2 uv = float2(grid.x / FlagColumns, 1.0f - grid.y / FlagRows);
    float3 p = float3(grid.x * (1.7f / FlagColumns), 0.5f - grid.y / FlagRows, 0.0f);
    const float u = uv.x;
    p.z += sin(u * 5.0f - time * 6.0f) * 0.16f * u + sin(u * 9.0f - time * 9.0f) * 0.05f * u;
    p.y -= u * u * 0.12f;

    const float c = cos(draw0.w);
    const float s = sin(draw0.w);
    FlagOutput output;
    output.worldPosition = draw0.xyz + float3(c * p.x + s * p.z, p.y, -s * p.x + c * p.z);
    output.uv = uv;
    output.shade = cos(u * 5.0f - time * 6.0f);
    output.position = mul(float4(output.worldPosition, 1.0f), meadowToClip);
    return output;
}

float4 PSFlag(FlagOutput input) : SV_TARGET
{
    float3 color = float3(0.78f, 0.17f, 0.14f);
    // 가운데를 가로지르는 금빛 띠입니다.
    if (abs(input.uv.y - 0.5f) < 0.09f && input.uv.x > 0.15f)
    {
        color = float3(0.95f, 0.82f, 0.35f);
    }
    color *= 0.8f + 0.25f * input.shade;
    color = Paint(color, 0.8f * ShadowAt(input.worldPosition, 0.001f), 0.8f);
    return ToTarget(Air(color, input.worldPosition), 1.0f);
}
