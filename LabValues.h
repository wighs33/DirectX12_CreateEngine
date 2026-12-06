#pragma once

#include "D3D12Config.h"
#include "ShadowSettings.h"
#include "Transform.h"

#include <DirectXMath.h>
#include <d3d12.h>

#include <cstddef>
#include <cstdint>
#include <vector>

// 실험실 스위치가 정한 값 중 CPU와 PSO가 쓰는 것입니다. GraphicsLab이 Frame마다 채웁니다.
// 모든 값의 기본은 실험실이 없을 때의 엔진과 같습니다.
struct LabRenderState
{
    // PSO의 깊이 비교와 컬링입니다.
    bool depthTest = true;
    D3D12_CULL_MODE toonCullMode = D3D12_CULL_MODE_BACK;
    bool outlineFrontCull = true;

    // 끄면 카메라 밖의 물체도 모두 그립니다. 고정하면 아래 행렬로 고릅니다.
    bool frustumCulling = true;
    bool isCullingFrozen = false;
    DirectX::XMFLOAT4X4 frozenViewProjection{};

    TransformOrder transformOrder = TransformOrder::ScaleRotateTranslate;

    // 장면을 그리는 Render Target과 그림자 맵의 크기와 형식입니다.
    UINT sampleCount = D3D12Config::SceneSampleCount;
    UINT shadowResolution = ShadowSettings::Resolution;
    bool slopeScaledShadowBias = true;
    bool srgbTexture = true;
    bool srgbTarget = true;

    // 칠한 횟수만큼 밝게 그리는 보기입니다. 큐브 밭을 뒤에서부터 그려 차이를 견줄 수 있습니다.
    bool overdraw = false;
    bool reverseFieldOrder = false;

    // 실험실이 장면과 따로 그리는 물체입니다.
    bool showCubeField = false;
    UINT cubeFieldSide = 32;
    bool instancing = true;
    bool showGlass = false;
    bool sortGlass = true;
    bool glassDepthWrite = false;

    // 코드로 그린 초원 배경과, 엔진의 Far 평면 너머를 깊이 범위를 따로 잡아 그리는지입니다.
    bool showMeadow = true;
    bool meadowDepthSplit = true;

    // 장면을 그릴 RTV의 형식입니다. PSO도 같은 형식으로 만들어야 합니다.
    DXGI_FORMAT GetSceneTargetFormat() const
    {
        return srgbTarget
            ? D3D12Config::SceneTargetFormat
            : D3D12Config::SceneLinearTargetFormat;
    }
};

// 실험실 스위치가 정한 값 중 Shader가 읽는 것입니다.
struct LabShaderValues
{
    // 0 툰, 1 Lambert, 2 Half Lambert, 3 Blinn-Phong
    UINT lightingModel = 0;
    // 0 끔, 1 노멀, 2 UV, 3 깊이 버퍼 값, 4 선형 깊이, 5 그림자
    UINT debugView = 0;
    // 0 Point, 1 Bilinear, 2 Trilinear, 3 Anisotropic
    UINT textureFilter = 2;
    // 0 가장 큰 그림만, 1 밉맵, 2 밉맵 단계를 색으로
    UINT mipmapMode = 1;
    float specularPower = 32.0f;
    // 픽셀마다 더하는 쓸모없는 계산의 양입니다.
    UINT pixelCost = 0;
    // 0 한 번 견주기, 1 열여섯 자리 평균(PCF)
    UINT shadowFilter = 1;
    // 0 베이크한 외곽선 방향, 1 정점의 노멀
    UINT outlineNormalSource = 0;
    // 그림자 바이어스에 곱하는 배수입니다.
    float shadowDepthBiasScale = 1.0f;
    float shadowNormalBiasScale = 1.0f;
};

// 한 번만 처리하면 되는 요청입니다. GPU가 쉬는 사이에 D3D12Context가 처리합니다.
struct LabRequests
{
    bool clearPipelines = false;
    bool prebuildPipelines = false;
};

// GPU가 구간 하나에 쓴 시간입니다.
struct GpuTimeSection
{
    const char* name = "";
    float milliseconds = 0.0f;
};

// 렌더러가 재어 실험실 창에 보여 줄 값입니다. 지난 Frame의 것입니다.
struct LabReadings
{
    std::vector<GpuTimeSection> gpuSections;
    float gpuTotalMilliseconds = 0.0f;

    std::size_t pipelineCount = 0;
    float lastPipelineMilliseconds = 0.0f;
    float prebuildMilliseconds = 0.0f;

    // 큐브 밭의 명령을 기록하는 데 CPU가 쓴 시간과 그리기 명령 수입니다.
    float fieldRecordMilliseconds = 0.0f;
    std::uint32_t fieldDrawCalls = 0;

    // ImGui 창에 그림자 맵을 그릴 때 쓰는 값입니다. 0이면 아직 없습니다.
    std::uint64_t shadowMapPreview = 0;

    // 시작할 때 초원을 CPU에서 만들고 GPU에 올리는 데 걸린 시간입니다.
    float meadowBuildMilliseconds = 0.0f;
};
