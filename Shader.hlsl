// HLSL : High-Level Shader Language의 약자로, GPU에서 실행할 프로그램을 작성하는 언어

// C++ Root Signature의 첫 번째 Parameter가 가리키는 Vertex Shader용 b0 Constant Buffer입니다.
cbuffer TransformBuffer : register(b0)
{
    float4x4 worldViewProjection;
    float4x4 world;
    float4x4 worldInverseTranspose;
};

// 한 Frame 동안 모든 물체가 함께 쓰는 값입니다. SceneConstants의 FrameConstants와 배치가 같습니다.
cbuffer FrameBuffer : register(b1)
{
    float4 lightDirection;
    float4 lightColor;
    float4 ambientColor;
    float3 cameraPosition;
    float screenHeightOverWidth;
    float4x4 viewProjection;
    float4x4 lightViewProjection;
    float shadowDepthBias;
    float shadowNormalBias;
    float shadowTexelUv;
    float framePadding;
    // 실험실 스위치가 고른 값입니다. C++의 LabShaderValues와 카메라에서 옵니다.
    uint lightingModel;
    uint debugView;
    uint textureFilter;
    uint mipmapMode;
    float specularPower;
    uint pixelCost;
    uint shadowFilter;
    uint outlineNormalSource;
    float cameraNear;
    float cameraFar;
    uint isOrthographic;
    uint srgbTarget;
};

// C++ Root Signature의 네 번째 Parameter가 가리키는 재질별 그림체 값입니다. Material.h의 MaterialConstants와 배치가 같습니다.
cbuffer MaterialBuffer : register(b2)
{
    float3 shadeColor;
    float shadeThreshold;
    float3 rimColor;
    float rimStrength;
    float shadeSoftness;
    float ambientWeight;
    float rimWidth;
    float materialPadding;
    float3 outlineColor;
    float outlineWidth;
};

// 실험실이 장면 밖의 물체를 그릴 때 그리기마다 바꾸는 값입니다. Buffer 없이 Root Signature에 바로 담깁니다.
cbuffer LabDrawBuffer : register(b3)
{
    float4 labDraw0;
    float4 labDraw1;
};

// C++ Root Signature의 두 번째 Parameter와 Static Sampler가 각각 t0와 s0에 연결됩니다.
Texture2D texture0 : register(t0);
SamplerState sampler0 : register(s0);

// 빛에서 본 깊이와, 그 깊이보다 가까운지 견준 결과를 섞어 주는 Sampler입니다.
Texture2D<float> shadowMap : register(t1);
SamplerComparisonState shadowSampler : register(s1);

// 실험실에서 고르는 다른 필터입니다. sampler0이 Trilinear입니다.
SamplerState pointSampler : register(s2);
SamplerState bilinearSampler : register(s3);
SamplerState anisotropicSampler : register(s4);
// PCF를 끈 그림자는 그림자 맵의 한 칸과만 견줍니다.
SamplerComparisonState shadowPointSampler : register(s5);

// Input Assembler가 Vertex Buffer에서 읽어 Vertex Shader에 전달할 데이터입니다.
struct VertexInput
{
    float3 position : POSITION;
    float4 color : COLOR;
    float2 uv : TEXCOORD;
    float3 normal : NORMAL;
    float3 outlineNormal : NORMAL1;
};

// Vertex Shader가 Rasterizer와 Pixel Shader로 전달할 데이터입니다.
struct VertexOutput
{
    float4 position : SV_POSITION;
    float4 color : COLOR;
    float2 uv : TEXCOORD;
    float3 worldNormal : NORMAL;
    float3 worldPosition : POSITION;
};

// Shader 실행이 시작되는 함수 : Vertex마다 실행
// Object Space 위치에 WVP Matrix를 적용해 Clip Space로 변환하고 색상은 그대로 전달합니다.
VertexOutput VSMain(VertexInput input)
{
    VertexOutput output;
    output.position = mul(float4(input.position, 1.0f), worldViewProjection);
    output.color = input.color;
    output.uv = input.uv;
    output.worldNormal = normalize(
        mul(float4(input.normal, 0.0f), worldInverseTranspose).xyz);
    output.worldPosition = mul(float4(input.position, 1.0f), world).xyz;
    return output;
}

// 빛이 닿으면 1, 앞의 물체에 가려지면 0을 반환합니다.
float SampleShadow(float3 worldPosition)
{
    // 빛의 시점으로 옮긴 자리(-1~1)를 그림자 맵의 UV(0~1)로 바꿉니다. UV는 아래로 갈수록 커집니다.
    const float3 lightPosition =
        mul(float4(worldPosition, 1.0f), lightViewProjection).xyz;
    const float2 uv = lightPosition.xy * float2(0.5f, -0.5f) + 0.5f;
    const float depth = saturate(lightPosition.z);

    // 실험실에서 PCF를 끄면 한 칸과만 견주어 그림자 맵의 칸 모양이 계단처럼 그대로 보입니다.
    float visibility = shadowMap.SampleCmpLevelZero(shadowPointSampler, uv, depth);
    if (shadowFilter != 0)
    {
        // 두 칸씩 떨어진 열여섯 자리에서 견준 결과를 평균해 칸 모양의 계단을 없앱니다.
        // Sampler가 한 자리마다 이웃한 네 칸을 섞으므로 빈틈이 생기지 않습니다.
        visibility = 0.0f;
        for (int y = -3; y <= 3; y += 2)
        {
            for (int x = -3; x <= 3; x += 2)
            {
                visibility += shadowMap.SampleCmpLevelZero(
                    shadowSampler,
                    uv + float2(x, y) * shadowTexelUv,
                    depth);
            }
        }

        // 부드러워진 가장자리를 다시 좁혀 그림자도 두 단으로 끊습니다.
        visibility = smoothstep(0.35f, 0.65f, visibility / 16.0f);
    }
    return visibility;
}

// 실험실에서 고른 필터와 밉맵 설정으로 재질의 Texture를 읽습니다.
// 화면에서 UV가 얼마나 빨리 바뀌는지(미분)로 GPU가 밉맵 단계를 고릅니다. 0을 주면 가장 큰 그림만 읽습니다.
float4 SampleTexture(float2 uv)
{
    float2 gradientX = ddx(uv);
    float2 gradientY = ddy(uv);
    if (mipmapMode == 0)
    {
        gradientX = float2(0.0f, 0.0f);
        gradientY = float2(0.0f, 0.0f);
    }

    float4 color;
    if (textureFilter == 0)
    {
        color = texture0.SampleGrad(pointSampler, uv, gradientX, gradientY);
    }
    else if (textureFilter == 1)
    {
        color = texture0.SampleGrad(bilinearSampler, uv, gradientX, gradientY);
    }
    else if (textureFilter == 3)
    {
        color = texture0.SampleGrad(anisotropicSampler, uv, gradientX, gradientY);
    }
    else
    {
        color = texture0.SampleGrad(sampler0, uv, gradientX, gradientY);
    }
    return color;
}

// GPU가 고른 밉맵 단계를 색으로 바꿉니다. 0단계 빨강부터 주황, 노랑, 초록, 하늘, 파랑 순입니다.
float3 GetMipLevelColor(float2 uv)
{
    static const float3 levelColors[6] =
    {
        float3(0.90f, 0.05f, 0.05f),
        float3(0.90f, 0.35f, 0.02f),
        float3(0.85f, 0.80f, 0.05f),
        float3(0.10f, 0.70f, 0.10f),
        float3(0.05f, 0.55f, 0.85f),
        float3(0.10f, 0.15f, 0.90f)
    };
    const float level = mipmapMode == 0
        ? 0.0f
        : clamp(texture0.CalculateLevelOfDetail(sampler0, uv), 0.0f, 5.0f);
    const uint lower = (uint)floor(level);
    const uint upper = min(lower + 1, 5);
    return lerp(levelColors[lower], levelColors[upper], frac(level));
}

// 실험실에서 고른 조명 모델로 표면의 색을 구합니다. 빛 계산은 모두 선형 색으로 합니다.
float3 ShadeSurface(float3 baseColor, float3 normal, float3 worldPosition, float shadow)
{
    const float3 surfaceToLight = normalize(-lightDirection.xyz);
    const float3 surfaceToCamera = normalize(cameraPosition - worldPosition);
    const float lightAmount = dot(normal, surfaceToLight);
    const float3 light = lightColor.rgb * lightColor.w;

    // 그늘에도 조금은 보이도록 모든 모델에 같은 ambient를 더합니다.
    float3 color = baseColor * ambientColor.rgb * ambientWeight;

    if (lightingModel == 1)
    {
        // Lambert : 빛과 노멀이 이루는 각의 cos만큼 밝습니다. 빛을 등진 쪽에는 ambient만 남습니다.
        color += baseColor * light * (saturate(lightAmount) * shadow);
    }
    else if (lightingModel == 2)
    {
        // Half Lambert : -1~1을 0~1로 옮기고 제곱해, 빛을 등진 쪽도 완전히 어두워지지 않습니다.
        const float wrapped = lightAmount * 0.5f + 0.5f;
        color += baseColor * light * (wrapped * wrapped * shadow);
    }
    else if (lightingModel == 3)
    {
        // Blinn-Phong : Lambert에 반사광을 더합니다. 빛과 시선의 가운데 방향이 노멀과 가까울수록 밝습니다.
        const float3 halfVector = normalize(surfaceToLight + surfaceToCamera);
        const float specular = pow(saturate(dot(normal, halfVector)), specularPower) *
            step(0.0f, lightAmount);
        color += baseColor * light * (saturate(lightAmount) * shadow);
        color += light * (specular * shadow * 0.5f);
    }
    else
    {
        // 툰 : 빛을 받는 정도를 밝은 면(1)과 그늘(0) 두 단으로 끊습니다. shadeSoftness는 경계가 번지는 폭입니다.
        const float facing = smoothstep(
            shadeThreshold - shadeSoftness,
            shadeThreshold + shadeSoftness,
            lightAmount);

        // 그림자가 진 곳도 그늘과 같은 단으로 두어 같은 그늘색이 되게 합니다.
        const float lit = facing * shadow;

        // 그늘은 어둡게 누르지 않고 재질마다 정한 색을 곱합니다.
        color = baseColor * lerp(shadeColor, 1.0f, lit) *
            lightColor.rgb * lightColor.w + color;

        // 시선과 거의 직각인 가장자리 중 빛을 받는 쪽에만 밝은 테두리를 더합니다.
        const float rim = step(
            1.0f - rimWidth,
            1.0f - saturate(dot(normal, surfaceToCamera))) * lit;
        color += rimColor * (rimStrength * rim);
    }
    return color;
}

// 깊이 버퍼의 값(0~1)을 카메라 앞쪽으로 떨어진 거리로 되돌립니다.
float GetViewDepth(float bufferDepth)
{
    // 직교 투영은 거리에 비례하고, 원근 투영은 거리의 역수에 비례합니다.
    const float perspectiveDepth =
        cameraNear * cameraFar / (cameraFar - bufferDepth * (cameraFar - cameraNear));
    const float orthographicDepth =
        cameraNear + bufferDepth * (cameraFar - cameraNear);
    return isOrthographic != 0 ? orthographicDepth : perspectiveDepth;
}

// 실험실의 Debug View : 빛 계산 대신 중간값 하나를 색으로 보여 줍니다.
float3 GetDebugColor(VertexOutput input, float3 normal, float shadow)
{
    // 5는 그림자입니다. 빛이 닿으면 흰색, 가려지면 검은색입니다.
    float3 color = shadow.xxx;
    if (debugView == 1)
    {
        // 노멀 -1~1을 0~1로 옮깁니다. 오른쪽(+X)은 빨강, 위(+Y)는 초록, 안쪽(+Z)은 파랑이 섞입니다.
        color = normal * 0.5f + 0.5f;
    }
    else if (debugView == 2)
    {
        color = float3(frac(input.uv), 0.0f);
    }
    else if (debugView == 3)
    {
        // 깊이 버퍼에 실제로 쓰이는 값입니다. 원근 투영에서는 조금만 멀어져도 1에 가까워집니다.
        color = input.position.zzz;
    }
    else if (debugView == 4)
    {
        // 카메라에서 떨어진 거리를 10m까지 0~1로 보여 줍니다.
        color = saturate(GetViewDepth(input.position.z) / 10.0f).xxx;
    }
    return color;
}

// 값을 화면에 그 밝기 그대로 보여 줍니다. sRGB Render Target은 저장할 때 밝기를 올리므로 미리 되돌립니다.
float3 ToScreen(float3 value)
{
    return srgbTarget != 0 ? pow(saturate(value), 2.2f) : value;
}

// 실험실의 Pixel Cost만큼 쓸모없는 계산을 되풀이해 Pixel Shader를 무겁게 만듭니다.
float3 AddPixelCost(float3 color, float2 uv)
{
    float value = 0.0f;
    [loop]
    for (uint index = 0; index < pixelCost * 32; ++index)
    {
        value = sin(value + uv.x * 3.1f + index * 0.01f);
    }

    // 화면에 보이지 않을 만큼 작게 더해, 컴파일러가 계산을 지우지 못하게 합니다.
    return color + value * 1.0e-6f;
}

// Shader 실행이 시작되는 함수 : Rasterizer가 만든 Pixel 후보마다 실행
// Rasterizer가 보간한 UV로 Texture를 Sample하고 Vertex 색상을 곱한 바탕색에 명암을 입혀 출력합니다.
// Texture는 읽을 때 선형 색이 되고 출력은 RTV가 sRGB로 바꾸므로 빛 계산은 모두 선형 색으로 합니다.
float4 PSMain(VertexOutput input) : SV_TARGET
{
    float4 textureColor = SampleTexture(input.uv);

    // 밉맵 단계를 구하는 미분은 분기 밖에서 계산합니다.
    const float3 mipLevelColor = GetMipLevelColor(input.uv);
    if (mipmapMode == 2)
    {
        textureColor.rgb = lerp(textureColor.rgb, mipLevelColor, 0.65f);
    }

    const float4 baseColor = textureColor * input.color;
    const float3 normal = normalize(input.worldNormal);
    const float shadow = SampleShadow(input.worldPosition);

    if (debugView != 0)
    {
        return float4(ToScreen(GetDebugColor(input, normal, shadow)), 1.0f);
    }

    const float3 color = ShadeSurface(
        baseColor.rgb,
        normal,
        input.worldPosition,
        shadow);
    return float4(AddPixelCost(color, input.uv), baseColor.a);
}

// 실험실의 Overdraw 보기 : 칠할 때마다 같은 양을 더해, 여러 번 칠한 픽셀일수록 밝아집니다.
float4 PSOverdraw() : SV_TARGET
{
    return float4(0.10f, 0.045f, 0.015f, 1.0f);
}

// 외곽선용 Vertex Shader : 정점을 화면에서 바깥쪽으로 정해진 픽셀만큼 밀어냅니다.
// 앞면은 PSO의 컬링으로 지우므로 부풀어 나온 뒷면만 테두리로 남습니다.
float4 VSOutline(VertexInput input) : SV_POSITION
{
    float4 position = mul(float4(input.position, 1.0f), worldViewProjection);

    // 실험실에서 끄면 베이크한 방향 대신 정점의 노멀로 밀어, 각진 모서리에서 외곽선이 갈라집니다.
    const float3 sourceNormal =
        outlineNormalSource == 0 ? input.outlineNormal : input.normal;

    // 밀어낼 방향을 화면 방향으로 바꿉니다. 투영 행렬이 줄여 둔 가로를 되돌려 픽셀 기준의 방향을 얻습니다.
    const float3 worldNormal = mul(
        float4(sourceNormal, 0.0f),
        worldInverseTranspose).xyz;
    float2 direction = mul(float4(worldNormal, 0.0f), viewProjection).xy;
    direction.x /= screenHeightOverWidth;
    direction = normalize(direction + float2(1.0e-5f, 0.0f));

    // 높이가 1080인 화면을 기준으로 한 픽셀 두께라서 해상도가 달라도 그림체가 같습니다.
    // 화면 좌표는 -1~1이므로 1픽셀은 2 / 1080이고, 나중에 w로 나눠지므로 미리 곱해 거리와 상관없게 합니다.
    float2 offset = direction * (outlineWidth * 2.0f / 1080.0f);
    offset.x *= screenHeightOverWidth;
    position.xy += offset * position.w;
    return position;
}

// 외곽선용 Pixel Shader : 빛과 상관없이 재질에 정한 색 하나로 칠합니다.
float4 PSOutline() : SV_TARGET
{
    return float4(outlineColor, 1.0f);
}

// 그림자용 Vertex Shader : 정점을 카메라 대신 빛의 시점으로 옮깁니다. Pixel Shader 없이 깊이만 남습니다.
float4 VSShadow(VertexInput input) : SV_POSITION
{
    float3 worldPosition = mul(float4(input.position, 1.0f), world).xyz;
    const float3 worldNormal = normalize(
        mul(float4(input.normal, 0.0f), worldInverseTranspose).xyz);
    const float3 lightTravel = normalize(lightDirection.xyz);

    // 빛의 반대쪽으로 조금, 비스듬한 면일수록 표면 안쪽으로 더 밀어 자기 그림자의 얼룩을 막습니다.
    const float slope = 1.0f - saturate(dot(worldNormal, -lightTravel));
    worldPosition += lightTravel * shadowDepthBias;
    worldPosition -= worldNormal * (slope * shadowNormalBias);
    return mul(float4(worldPosition, 1.0f), lightViewProjection);
}

// 실험실 큐브 밭의 색입니다. 번호마다 돌아가며 칠합니다.
float3 GetFieldColor(uint index)
{
    static const float3 fieldColors[4] =
    {
        float3(0.80f, 0.33f, 0.20f),
        float3(0.25f, 0.55f, 0.78f),
        float3(0.92f, 0.75f, 0.30f),
        float3(0.40f, 0.70f, 0.45f)
    };
    return fieldColors[index % 4];
}

// 실험실 큐브 밭 : 같은 큐브를 격자로 늘어놓습니다. 인스턴싱이면 한 번의 그리기로 모두 그립니다.
// labDraw0 = (한 변의 개수, 이번 그리기의 첫 번호, 간격, 크기), labDraw1 = (가운데 xyz, 거꾸로 그리기)
VertexOutput VSField(VertexInput input, uint instanceId : SV_InstanceID)
{
    const uint side = (uint)labDraw0.x;
    const uint drawIndex = (uint)labDraw0.y + instanceId;
    // 거꾸로 그리면 카메라에서 먼 줄부터 그립니다.
    const uint index = labDraw1.w > 0.5f ? side * side - 1 - drawIndex : drawIndex;
    const float2 cell = float2(index % side, index / side) - (side - 1) * 0.5f;
    const float3 worldPosition = input.position * labDraw0.w +
        labDraw1.xyz + float3(cell.x, 0.0f, cell.y) * labDraw0.z;

    VertexOutput output;
    output.position = mul(float4(worldPosition, 1.0f), viewProjection);
    output.color = float4(GetFieldColor(index), 1.0f);
    output.uv = input.uv;
    output.worldNormal = input.normal;
    output.worldPosition = worldPosition;
    return output;
}

// 큐브 밭은 재질 없이 두 단 명암만 입힙니다.
float4 PSField(VertexOutput input) : SV_TARGET
{
    const float3 normal = normalize(input.worldNormal);
    const float facing = step(0.0f, dot(normal, normalize(-lightDirection.xyz)));
    const float lit = facing * SampleShadow(input.worldPosition);
    float3 color = input.color.rgb * lerp(0.45f, 1.0f, lit) *
        lightColor.rgb * lightColor.w;
    color += input.color.rgb * ambientColor.rgb * 0.3f;
    return float4(AddPixelCost(color, input.uv), 1.0f);
}

// 실험실 유리판 : 바닥에 누운 Plane(-2~2)을 세워 labDraw0.xyz에 놓고 한 변을 labDraw0.w로 맞춥니다.
float4 VSGlass(VertexInput input) : SV_POSITION
{
    const float scale = labDraw0.w / 4.0f;
    const float3 local = float3(input.position.x, input.position.z, 0.0f) * scale;
    return mul(float4(local + labDraw0.xyz, 1.0f), viewProjection);
}

// 유리판은 labDraw1의 색과 알파 그대로 칠하고, 섞는 일은 PSO의 Blend가 합니다.
float4 PSGlass() : SV_TARGET
{
    return labDraw1;
}
