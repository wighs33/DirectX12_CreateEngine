#include "D3D12Context.h"

#include "GpuBarrier.h"

#include <cstdio>

D3D12Context::~D3D12Context()
{
    imguiLayer_.Shutdown(commandContext_);
}

bool D3D12Context::Initialize(HWND window, UINT width, UINT height)
{
    window_ = window;
    width_ = width;
    height_ = height;

    // DirectX 12 초기화 흐름을 주제별 객체에 순서대로 위임합니다.
    if (!deviceResources_.Initialize())
        return false;

    ID3D12Device* const device = deviceResources_.GetDevice();

    if (!commandContext_.Initialize(device))
        return false;
    if (!swapChain_.Initialize(
        deviceResources_.GetFactory(),
        device,
        commandContext_.GetCommandQueue(),
        window,
        width,
        height))
    {
        return false;
    }

    lab_.Initialize(device);
    if (!sceneTarget_.Initialize(
            device,
            width,
            height,
            lab_.GetRenderState().sampleCount))
    {
        return false;
    }
    if (!resourceManager_.Initialize(device, commandContext_))
        return false;
    if (!sceneRenderer_.Initialize(device, resourceManager_.GetTextureHeap()))
        return false;
    if (!meadowRenderer_.Initialize(device, commandContext_, resourceManager_.GetTextureHeap()))
        return false;
    labReadings_.meadowBuildMilliseconds = meadowRenderer_.GetBuildMilliseconds();
    // 물 시뮬레이션은 초원의 징검다리 돌을 받아 그 둘레로 흐릅니다. 없어도 엔진은 돌아갑니다.
    isFluidReady_ = fluidSimulation_.Initialize(
        device,
        commandContext_,
        meadowRenderer_.GetSteppingStones(),
        lab_.GetRenderState().fluidFlowRate);
    if (!isFluidReady_)
    {
        std::fprintf(stderr, "물 시뮬레이션을 만들지 못해 끈 채로 둡니다.\n");
    }
    if (!gpuTimer_.Initialize(device, commandContext_.GetCommandQueue()))
        return false;
    if (!imguiLayer_.Initialize(device, commandContext_, window))
        return false;
    ShowShadowMapInLab();

    camera_.SetAspectRatio(
        static_cast<float>(width) / static_cast<float>(height));
    sceneEditor_.Initialize(
        window,
        scene_,
        camera_,
        resourceManager_,
        lab_,
        labReadings_);

    return true;
}

void D3D12Context::Update(float deltaTime)
{
    imguiLayer_.BeginFrame();
    if (statistics_.Update(deltaTime))
    {
        SetWindowTextW(window_, statistics_.CreateTitle().c_str());
    }
    sceneEditor_.Update(deltaTime, sceneTarget_.GetViewport());
    meadowRenderer_.Update(deltaTime);

    // 편집 화면에서 바꾼 실험실 값을 이번 Frame을 그리기 전에 카메라와 GPU Resource에 반영합니다.
    lab_.ApplyToCamera(camera_);
    ApplyLabChanges();

    const LabRenderState& lab = lab_.GetRenderState();
    fluidSimulation_.Update(deltaTime, IsFluidActive(lab), lab.fluidFlowRate);
}

bool D3D12Context::RenderFrame()
{
    if (!sceneRenderer_.Prepare(
            deviceResources_.GetDevice(),
            commandContext_,
            scene_,
            resourceManager_))
    {
        return false;
    }
    statistics_.BeginFrame(scene_.GetGameObjectCount());

    const LabRenderState& lab = lab_.GetRenderState();

    // SwapChain에서 이번 Frame Resource를 식별할 현재 BackBuffer Index를 먼저 얻습니다.
    const UINT frameIndex = swapChain_.GetCurrentFrameIndex();

    // [1~3단계] Fence 확인 -> CommandAllocator Reset -> CommandList Reset을 수행합니다.
    if (!commandContext_.BeginFrame(frameIndex))
    {
        return false;
    }

    // 이 Frame 칸을 지난번에 썼을 때 잰 GPU 시간을 읽습니다. Fence로 이미 끝난 것을 확인했습니다.
    gpuTimer_.BeginFrame(frameIndex, labReadings_);
    // 물 입자도 이 Frame 칸에 복사해 둔 것을 읽어 실험실 값을 셉니다.
    if (isFluidReady_)
    {
        fluidSimulation_.ReadBack(frameIndex, labReadings_.fluid);
    }

    // [4단계] 현재 Index에 대응하는 BackBuffer를 선택합니다.
    ID3D12GraphicsCommandList* const commandList = commandContext_.GetCommandList();
    ID3D12Resource* const backBuffer = swapChain_.GetBackBuffer(frameIndex);
    gpuTimer_.Mark(commandList, "Start");

    // 초원이 수면을 그리기 전에 여울의 물을 몇 걸음 옮기고 수면 격자를 채웁니다.
    if (IsFluidActive(lab))
    {
        fluidSimulation_.Record(commandList, frameIndex, lab.fluidAllPairs);
    }
    gpuTimer_.Mark(commandList, "Water sim");

    // [5~6단계] 그릴 물체를 고르고 모든 패스가 함께 쓰는 것을 연결합니다.
    sceneRenderer_.BeginFrame(
        commandList,
        frameIndex,
        scene_,
        camera_,
        resourceManager_,
        lab,
        lab_.GetShaderValues(),
        statistics_);

    // 화면을 그리기 전에 7~16단계를 그림자 맵에 먼저 한 번 실행합니다.
    sceneRenderer_.RenderShadow(
        commandList,
        frameIndex,
        resourceManager_,
        lab,
        statistics_);

    // 초원은 Overdraw 보기와 디버그 보기에서는 그리지 않아 장면의 물체만 보이게 합니다.
    const TextureHeap& textureHeap = resourceManager_.GetTextureHeap();
    const bool isMeadowVisible = IsMeadowVisible(lab);
    if (isMeadowVisible)
    {
        // 엔진의 그림자 카메라가 이번 Frame의 자리로 옮겨진 뒤에 초원의 값을 씁니다.
        meadowRenderer_.BeginFrame(frameIndex, CreateMeadowInput(lab));
        meadowRenderer_.RenderShadow(commandList, frameIndex, textureHeap, statistics_);
        sceneRenderer_.BindCommonState(commandList, frameIndex, resourceManager_);
    }
    gpuTimer_.Mark(commandList, "Shadow map");

    // [7~11단계] 그릴 영역과 대상을 정하고 이전 Frame의 색과 깊이를 지웁니다.
    // Overdraw 보기는 칠한 만큼 더하므로 검은색에서 시작합니다.
    sceneTarget_.Begin(commandList, lab.srgbTarget, lab.overdraw);

    // 엔진의 Far 평면 너머의 산과 하늘을 먼저 그리고 깊이만 지웁니다.
    // 먼 패스는 near를 90m로 잡아 먼 산도 깊이를 촘촘하게 나누고, 장면은 원래 범위(기본 0.1~100m)로 그립니다.
    if (isMeadowVisible && lab.meadowDepthSplit)
    {
        meadowRenderer_.RenderFar(commandList, frameIndex, textureHeap, statistics_);
        sceneTarget_.ClearDepth(commandList);
        sceneRenderer_.BindCommonState(commandList, frameIndex, resourceManager_);
    }
    gpuTimer_.Mark(commandList, "Far meadow");

    // [12~16단계] 장면의 물체와 외곽선을 그립니다.
    sceneRenderer_.RenderScene(
        commandList,
        frameIndex,
        resourceManager_,
        lab,
        statistics_);
    gpuTimer_.Mark(commandList, "Scene");

    // 가까운 초원을 장면과 같은 깊이 범위로 그려 캐릭터와 풀이 서로 가립니다.
    if (isMeadowVisible)
    {
        meadowRenderer_.RenderNear(commandList, frameIndex, textureHeap, statistics_);
        sceneRenderer_.BindCommonState(commandList, frameIndex, resourceManager_);
    }
    gpuTimer_.Mark(commandList, "Meadow");

    // 실험실을 켰을 때만 큐브 밭과 유리판을 장면 위에 그립니다.
    sceneRenderer_.RenderLabObjects(
        commandList,
        frameIndex,
        resourceManager_,
        lab,
        camera_,
        statistics_);
    gpuTimer_.Mark(commandList, "Lab objects");

    // [17단계] 표본의 평균을 내어 BackBuffer로 옮깁니다.
    sceneTarget_.ResolveTo(commandList, backBuffer, lab.srgbTarget);
    gpuTimer_.Mark(commandList, "Resolve");

    // 장면이 담긴 BackBuffer 위에 Editor를 덧그립니다.
    RenderEditor(commandList, frameIndex);
    gpuTimer_.Mark(commandList, "Editor UI");
    gpuTimer_.EndFrame(commandList);
    sceneRenderer_.ReadLabValues(labReadings_);

    // [18단계] Scene과 Editor 렌더링을 마친 BackBuffer를 다시 화면 표시 가능한 상태로 전환합니다.
    GpuBarrier::Transition(
        commandList,
        backBuffer,
        D3D12_RESOURCE_STATE_RENDER_TARGET,
        D3D12_RESOURCE_STATE_PRESENT);

    // [19~20단계] CommandList Close 후 완성된 명령을 GPU Queue에 제출합니다.
    if (!commandContext_.Execute())
        return false;

    // [21단계] 렌더링된 BackBuffer를 화면에 표시하고 다음 BackBuffer로 교체합니다.
    if (!swapChain_.Present())
        return false;

    // [22단계] 이 Frame의 GPU 작업 완료 지점을 Fence 값으로 Queue 뒤에 기록합니다.
    return commandContext_.SignalFrame(frameIndex);
}

void D3D12Context::RenderEditor(
    ID3D12GraphicsCommandList* commandList,
    UINT frameIndex)
{
    // ImGui의 색은 이미 sRGB 값이므로 변환하지 않는 RTV에 그립니다.
    const D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle = swapChain_.GetRTV(frameIndex);
    commandList->OMSetRenderTargets(1, &rtvHandle, FALSE, nullptr);
    imguiLayer_.Render(commandList);
}

void D3D12Context::ApplyLabChanges()
{
    const LabRenderState& lab = lab_.GetRenderState();
    const LabRequests requests = lab_.TakeRequests();
    if (requests.moveCameraToFluid || requests.moveCameraOverFluid)
    {
        MoveCameraToFluid(requests.moveCameraOverFluid);
    }

    const bool isSampleCountChanged =
        lab.sampleCount != sceneTarget_.GetSampleCount();
    const bool isShadowResolutionChanged =
        lab.shadowResolution != sceneRenderer_.GetShadowMap().GetResolution();
    // 물을 다시 채우면 GPU가 아직 복사 중일 수 있는 Upload Buffer를 다시 씁니다.
    const bool isFluidReloaded =
        isFluidReady_ &&
        (requests.resetFluid ||
         static_cast<UINT>(fluidSimulation_.GetSceneKind()) != lab.fluidScene);
    if (!isSampleCountChanged &&
        !isShadowResolutionChanged &&
        !requests.clearPipelines &&
        !requests.prebuildPipelines &&
        !isFluidReloaded)
    {
        return;
    }

    // GPU가 아직 쓰고 있을 수 있는 Resource와 PSO를 버리므로 먼저 모든 작업이 끝나기를 기다립니다.
    if (!commandContext_.WaitForGPU())
    {
        return;
    }

    ID3D12Device* const device = deviceResources_.GetDevice();
    if (isSampleCountChanged)
    {
        sceneTarget_.Initialize(device, width_, height_, lab.sampleCount);
    }
    if (isShadowResolutionChanged &&
        sceneRenderer_.ResizeShadowMap(
            device,
            resourceManager_.GetTextureHeap(),
            lab.shadowResolution))
    {
        ShowShadowMapInLab();
    }
    if (requests.clearPipelines)
    {
        sceneRenderer_.GetPipelines().Clear();
    }
    if (requests.prebuildPipelines)
    {
        labReadings_.prebuildMilliseconds =
            sceneRenderer_.PrebuildPipelines(lab_.GetSupportedSampleCounts());
    }
    if (isFluidReloaded &&
        !fluidSimulation_.Load(static_cast<FluidSceneKind>(lab.fluidScene), lab.fluidFlowRate))
    {
        isFluidReady_ = false;
    }
}

MeadowFrameInput D3D12Context::CreateMeadowInput(const LabRenderState& lab) const
{
    const ShadowMap& shadowMap = sceneRenderer_.GetShadowMap();

    MeadowFrameInput input;
    input.camera = &camera_;
    input.lightDirection = scene_.GetLighting().GetDirection();
    DirectX::XMStoreFloat4x4(
        &input.engineShadowViewProjection,
        sceneRenderer_.GetShadowCamera().GetViewProjectionMatrix());
    input.engineShadowSlot = shadowMap.GetDescriptorSlot();
    input.engineShadowResolution = shadowMap.GetResolution();
    input.engineShadowFilter = lab_.GetShaderValues().shadowFilter;
    input.sampleCount = lab.sampleCount;
    input.renderTargetFormat = lab.GetSceneTargetFormat();
    input.isDepthSplit = lab.meadowDepthSplit;
    if (IsFluidActive(lab))
    {
        input.fluid = fluidSimulation_.GetMeadowInput(lab.fluidParticleView);
    }
    return input;
}

bool D3D12Context::IsMeadowVisible(const LabRenderState& lab) const
{
    return lab.showMeadow && !lab.overdraw && lab_.GetShaderValues().debugView == 0;
}

bool D3D12Context::IsFluidActive(const LabRenderState& lab) const
{
    return isFluidReady_ && lab.showFluid && IsMeadowVisible(lab);
}

void D3D12Context::MoveCameraToFluid(bool isWide)
{
    if (!isFluidReady_)
    {
        return;
    }
    // 구간 좌표(u, v)로 잡은 카메라 자리, 높이, 바라볼 자리입니다.
    // 여울은 물가에서 돌다리를 비스듬히 보거나 구간 전체를 내려다보고,
    // 벽 시험은 하류 벽 앞을 가까이 보거나, 벽에서 되돌아가는 단이 지나는 하류 쪽 절반을 옆에서 봅니다.
    // 실험실 창이 화면의 오른쪽을 가리므로 벽은 화면 가운데에 오게 잡습니다.
    struct View
    {
        float eyeU;
        float eyeV;
        float height;
        float lookU;
    };
    const FluidScene& scene = fluidSimulation_.GetScene();
    const bool isWallTest = scene.kind == FluidSceneKind::WallTest;
    const View view = isWallTest
        ? (isWide ? View{ 6.0f, 12.0f, 4.5f, 9.0f } : View{ 8.0f, 4.0f, 2.0f, 11.5f })
        : (isWide ? View{ -9.0f, 9.5f, 7.5f, 0.5f } : View{ -3.0f, 6.5f, 2.8f, 1.0f });
    const DirectX::XMFLOAT2 eye = scene.section.ToMeadow(view.eyeU, view.eyeV);
    const DirectX::XMFLOAT2 look = scene.section.ToMeadow(view.lookU, 0.0f);
    const float height = view.height;
    const MeadowSpace& space = meadowRenderer_.GetSpace();
    const DirectX::XMFLOAT3 position =
        space.ToEnginePosition(DirectX::XMFLOAT3(eye.x, scene.drawHeight + height, eye.y));
    const DirectX::XMFLOAT3 target =
        space.ToEnginePosition(DirectX::XMFLOAT3(look.x, scene.drawHeight, look.y));
    camera_.SetPosition(position.x, position.y, position.z);
    camera_.SetTarget(target.x, target.y, target.z);
}

void D3D12Context::ShowShadowMapInLab()
{
    const ShadowMap& shadowMap = sceneRenderer_.GetShadowMap();
    labReadings_.shadowMapPreview = imguiLayer_.ShowTexture(
        deviceResources_.GetDevice(),
        shadowMap.GetResource(),
        shadowMap.CreateViewDescription());
}
