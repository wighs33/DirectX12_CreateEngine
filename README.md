# Pandora Engine

**DirectX 12 툰 렌더링 엔진 · 씬 에디터 · 카드 도감 · 그래픽스 실험실**

![Pandora Engine 에디터 · 2단 명암과 외곽선, 그림자로 그린 Luna](Docs/Readme/hero.webp)

C++와 DirectX 12로 만든 툰 렌더링 엔진입니다. 판도라 IP 게임(Pandora Arena, Pandora Battle)의 캐릭터를 게임과 같은 그림체로 그리는 것이 목표입니다. 그래서 사실적인 조명 대신 2단 명암, 외곽선, 그림자처럼 툰 렌더링에 필요한 것만 담습니다.

에디터의 물음표(`?`)를 누르면 그 기능이 어떤 클래스를 거쳐 움직이는지 엔진 안의 카드 도감으로 보여 줍니다. 그래픽스 실험실 창에서는 깊이 테스트, MSAA, 밉맵 같은 개념 26가지를 이 엔진의 화면에서 끄고 켜 보고, 물음표로 그 개념의 질문과 답, 스위치 값이 거쳐 가는 클래스를 엽니다. 장면 뒤에는 웹(Three.js)에서 코드로만 그린 초원을 D3D12로 옮긴 배경이 있고, 초원의 여울에서는 물을 입자 1만 9천 개로 나눠 GPU에서 흘립니다. 도감, 툰 렌더링, 실험실, 초원, 물 시뮬레이션 코드는 Claude Code와 함께 작성하고 있습니다.

[단계별로 만든 것](#단계별로-만든-것) · [툰 렌더링](#툰-렌더링-구현) · [그래픽스 실험실](#그래픽스-실험실) · [코드로 그린 초원](#코드로-그린-초원-배경) · [얕은 물 시뮬레이션](#여울의-얕은-물-시뮬레이션) · [도감](#물음표에서-클래스-카드까지) · [코드 구조](#코드-구조) · [빌드와 실행](#빌드와-실행) · [포트폴리오 페이지](https://hyeonsik-game-portfolio.vercel.app/projects/directx12-engine/)

## 한눈에 보기

| 항목 | 내용 |
|---|---|
| 언어와 API | C++17, DirectX 12, HLSL(실행할 때 `D3DCompileFromFile`로 컴파일) |
| 한 프레임 | 물 시뮬레이션 → 그림자 맵 → 먼 초원 → 2단 명암 → 외곽선 → 가까운 초원과 물 → MSAA 4배 평균 → 에디터 |
| 에디터 | Dear ImGui와 ImGuizmo로 만든 물체 만들기 · 고르기 · 옮기기, 장면 저장, 재질별 Style 패널 |
| 실험실 | 그래픽스 개념 26가지를 끄고 켜는 스위치, 스위치마다 클래스 · 도감 카드 · 질문과 답 |
| 배경 | 웹에서 만든 초원을 옮겨 풀 40만 포기와 나무, 망루를 인스턴싱으로 그리고, 먼 산은 깊이 범위를 나눠 그립니다 |
| 물 시뮬레이션 | 여울의 물을 입자 18,835개로 나눠 Compute Shader로 흘리는 얕은 물 SPH. 칸으로 이웃을 찾아 한 걸음 0.4\~0.5 ms, 벽 시험의 깊이는 이론과 0.02% 차이 |
| 모델 | glTF 2.0을 직접 만든 리더로 읽고, 텍스처는 WIC로 읽어 밉맵을 만듭니다 |
| 도감 | 카드 150장(클래스 134개), 기능 설명 43개, 단계 9개(커밋 86개) |
| 비교 | 같은 장면을 Pandora Arena 셰이더(Unity URP)로 그린 그림과 색 차이 중앙값 1\~4(0\~255) |

## 단계별로 만든 것

계획을 단계로 나눠 만들고, 단계마다 같은 카메라로 화면을 찍어 둡니다. 단계를 마칠 때마다 커밋과 그때 생긴 클래스를 도감에 적습니다.

<table>
<tr>
<td width="33%" valign="top"><img src="Docs/Readme/stage-0.webp" alt="0단계 화면 · 기본 조명으로 그린 큐브와 구"><br><b>0단계 · 엔진의 뼈대</b><br><sub>2026.08 – 11.23 · 커밋 25개</sub><br>삼각형 하나에서 시작해 물체를 놓고 고르고 옮기고 저장하는 편집기와 엔진 안 도감</td>
<td width="33%" valign="top"><img src="Docs/Readme/stage-1.webp" alt="1단계 화면 · 기본 조명으로 그린 T 포즈 Luna"><br><b>1단계 · Luna 띄우기</b><br><sub>2026.11.23 · 커밋 10개</sub><br>glTF 모델을 읽어 재질마다 자기 텍스처를 입히고 Luna를 T 포즈로 띄움</td>
<td width="33%" valign="top"><img src="Docs/Readme/stage-2.webp" alt="2단계 화면 · 밝은 면과 그늘 두 단으로 그린 Luna"><br><b>2단계 · 2단 명암</b><br><sub>2026.11.23 · 커밋 8개</sub><br>밝은 면과 그늘을 두 단으로 끊고, 재질마다 다른 그늘색과 림라이트</td>
</tr>
<tr>
<td width="33%" valign="top"><img src="Docs/Readme/stage-3.webp" alt="3단계 화면 · 외곽선을 더한 Luna"><br><b>3단계 · 외곽선</b><br><sub>2026.11.23 – 11.24 · 커밋 6개</sub><br>뒷면을 부풀려 거리와 해상도가 달라도 같은 굵기로 보이는 외곽선</td>
<td width="33%" valign="top"><img src="Docs/Readme/stage-4.webp" alt="4단계 화면 · 바닥에 그림자가 진 Luna"><br><b>4단계 · 그림자</b><br><sub>2026.11.24 – 11.25 · 커밋 10개</sub><br>그림자도 같은 두 단으로 끊고, MSAA 4배로 윤곽의 계단을 없앰</td>
<td width="33%" valign="top"><img src="Docs/Readme/stage-5.webp" alt="5단계 화면 · Style 패널과 Luna"><br><b>5단계 · 스타일 저장</b><br><sub>2026.11.25 – 12.02 · 커밋 11개</sub><br>재질마다 그림체 값을 고쳐 저장하는 Style 패널과 Unity로 옮기는 스크립트</td>
</tr>
<tr>
<td width="33%" valign="top"><img src="Docs/Readme/stage-6.webp" alt="6단계 화면 · 실험실의 디버그 보기로 법선을 색으로 칠한 Luna"><br><b>6단계 · 그래픽스 실험실</b><br><sub>2026.12.02 · 커밋 5개</sub><br>깊이 테스트부터 PSO 미리 만들기까지 그래픽스 개념 20가지를 끄고 켜 보는 실험실 창</td>
<td width="33%" valign="top"><img src="Docs/Readme/stage-meadow.webp" alt="번외 화면 · 코드로 그린 초원의 흙길 위에 선 Luna, 뒤로 망루와 오두막, 먼 산"><br><b>번외 · 코드로 그린 초원</b><br><sub>2026.12.07 · 커밋 8개</sub><br>웹에서 코드로만 그린 초원을 D3D12로 옮긴 배경과, 먼 산까지 그리는 깊이 범위 나누기</td>
<td width="33%" valign="top"><img src="Docs/Readme/stage-water.webp" alt="번외 화면 · 징검다리 돌 사이로 흐르는 여울의 물과 돌 뒤의 흰 거품"><br><b>번외 · 여울의 얕은 물</b><br><sub>2026.12.26 · 커밋 4개</sub><br>여울의 물을 입자로 나눠 GPU에서 흘리고, 칸으로 이웃을 찾아 모든 쌍을 견주는 것보다 10배 빠르게</td>
</tr>
</table>

## 툰 렌더링 구현

### 한 프레임의 순서

```mermaid
flowchart LR
    W["물 시뮬레이션<br/>FluidSimulation"] --> V["보이는 물체 고르기<br/>SceneVisibility"]
    V --> S["그림자 맵<br/>ShadowPass"]
    S --> F["먼 초원과 하늘<br/>MeadowRenderer"]
    F --> T["2단 명암<br/>ToonPass"]
    T --> O["외곽선<br/>OutlinePass"]
    O --> N["가까운 초원과 물<br/>MeadowRenderer"]
    N --> R["MSAA 4배 평균<br/>SceneTarget"]
    R --> E["에디터와 도감<br/>ImGuiLayer"]
    E --> P["화면에 표시<br/>D3D12SwapChain"]
```

`D3D12Context::RenderFrame`이 한 프레임을 이 순서로 기록합니다. 그림자 패스는 화면 밖에 있어도 빛의 시야에 든 물체를 그리고, 화면 패스는 카메라에 보이는 물체만 그립니다. 물체를 먼저 그려 두기 때문에 안쪽에 가려진 외곽선은 깊이 비교에서 지워집니다. 초원은 엔진의 Far 평면 너머를 먼저 그리고 깊이를 지운 뒤, 장면 다음에 가까운 부분을 장면과 같은 깊이 범위로 그려 캐릭터와 풀이 서로 가립니다([코드로 그린 초원 배경](#코드로-그린-초원-배경)). 여울의 물은 장면을 그리기 전에 Compute Shader로 몇 걸음 옮기고, 수면은 가까운 초원의 물 다음에 그립니다([여울의 얕은 물 시뮬레이션](#여울의-얕은-물-시뮬레이션)).

### 2단 명암과 림라이트

![선을 밀어 1단계의 기본 조명과 지금의 툰 셰이딩을 비교하는 움직이는 그림](Docs/Readme/look-wipe.webp)

<sub>같은 카메라와 같은 자리에서 찍은 1단계와 지금 화면입니다.</sub>

빛을 받는 정도(N·L)를 `smoothstep`으로 한 번 끊어 밝은 면과 그늘 두 단으로 나눕니다. 그늘은 검게 누르지 않고 재질마다 정한 색을 곱하고, 시선과 거의 직각인 가장자리에는 밝은 테두리(림라이트)를 더합니다. 식과 값은 Pandora Arena의 `Toon.shader`에서 옮겼습니다.

![가로축은 빛을 받는 정도, 세로축은 밝기. 1단계의 기본 조명은 비스듬히 올라가고 2단 명암은 경계 -0.45에서 한 번에 올라갑니다. 아래 띠는 각 단계의 식으로 계산한 Luna 피부색입니다.](Docs/Readme/toon-ramp.png)

```hlsl
// Shader.hlsl의 PSMain 일부
const float facing = smoothstep(
    shadeThreshold - shadeSoftness,
    shadeThreshold + shadeSoftness,
    dot(normal, surfaceToLight));
const float lit = facing * SampleShadow(input.worldPosition);
float3 color = baseColor.rgb * lerp(shadeColor, 1.0f, lit) * lightColor.rgb * lightColor.w;
```

### 외곽선

![각진 큐브의 외곽선. 왼쪽 두 개는 원래 법선으로 밀어 모서리가 갈라지고, 오른쪽 두 개는 베이크한 법선으로 밀어 이어집니다.](Docs/Readme/outline-corner.webp)

<sub>왼쪽: 원래 법선으로 밀면 모서리에서 선이 갈라집니다. 오른쪽: 베이크한 법선으로 밀면 이어집니다.</sub>

물체를 그린 뒤 앞면을 버리고 뒷면을 화면에서 정해진 픽셀만큼 바깥으로 밀어 한 번 더 그립니다(`OutlinePass`). 그래서 거리와 해상도가 달라도 선의 굵기가 같습니다. 각진 모서리에서는 정점마다 법선이 달라 선이 갈라지므로, 모델을 GPU에 올리기 전에 같은 자리 정점의 법선을 평균해 베이크해 둡니다(`OutlineNormalBaker`).

### 그림자

빛에서 본 깊이를 2048×2048 그림자 맵에 그립니다(`ShadowPass`). 명암을 계산할 때 두 칸씩 떨어진 열여섯 자리에서 깊이를 견주어 평균하고, 그 값을 다시 좁혀 그림자도 두 단으로 끊습니다. 그래서 그림자 진 곳과 그늘이 같은 색이 됩니다. 치우침(bias)과 부드러움은 Unity URP의 값에 맞췄습니다.

### MSAA 4배

![왼쪽부터 MSAA 없음, MSAA 4배, 같은 자리를 그린 Pandora Arena 셰이더](Docs/Readme/msaa.webp)

한 픽셀을 표본 네 개로 그린 뒤(`SceneTarget`) 선형 색으로 평균해 백 버퍼로 옮깁니다. 1픽셀 남짓한 외곽선에 보이던 계단이 사라집니다. 실험실에서는 표본 수를 1, 2, 4, 8개로 바꿔 볼 수 있습니다.

### Pandora Arena와 나란히 놓고 비교

<table>
<tr>
<td width="50%"><img src="Docs/Readme/arena-engine.webp" alt="Pandora Engine(DirectX 12)으로 그린 Luna"><br><sub>Pandora Engine (DirectX 12)</sub></td>
<td width="50%"><img src="Docs/Readme/arena-unity.webp" alt="Pandora Arena 셰이더(Unity URP)로 그린 Luna"><br><sub>Pandora Arena 셰이더 (Unity URP)</sub></td>
</tr>
</table>

같은 Luna를 같은 카메라와 빛으로 두 엔진에서 그려 픽셀 단위로 비교합니다. 이 장면의 색 차이는 중앙값 4, 평균 4.9이고, 세 장면에서는 중앙값 1\~4, 평균 4.2\~5.6입니다(0\~255, 둘 다 MSAA 4배). 남은 차이는 대부분 윤곽, 밉맵이 없는 무늬, 한 가지 색으로 넣은 주변광에서 납니다.

### 그림체를 파일로 옮기기

![처음 값으로 그린 엔진 화면, 값을 바꾼 엔진 화면, 그 파일을 가져온 Unity 재질](Docs/Readme/style.webp)

```mermaid
flowchart LR
    P["Style 패널<br/>재질마다 값 고치기"] --> J["Assets/Styles/<br/>PandoraStyle.json"]
    J --> U["Tools/Unity/<br/>PandoraStyleImporter.cs"]
    U --> M["Unity 재질<br/>같은 이름"]
```

Style 패널에서 그늘색, 경계, 림라이트, 외곽선 값을 고치면 화면이 바로 바뀝니다. 저장하면 `PandoraStyle.json`에서 바꾼 줄만 달라지고, Unity 스크립트가 같은 이름의 재질에 그 값을 넣습니다. Pandora Arena 재질의 복사본으로 확인했고, 실제 게임에는 아직 넣지 않았습니다.

## 그래픽스 실험실

![도감의 깊이 테스트 페이지. 질문과 답 아래에 스위치 값이 거쳐 가는 클래스가 순서대로 나옵니다](Docs/Readme/lab-question.webp)

<sub>실험실 창에서 Depth Test 옆의 물음표를 누르면 열리는 도감 페이지입니다.</sub>

아래 막대의 `Lab`을 누르면 오른쪽에 실험실 창이 열립니다. 그래픽스 개념 26가지를 이 엔진의 장면에서 하나씩 끄고 켜 보는 창입니다. 스위치마다 클래스 하나와 도감 카드가 있고, 스위치 옆의 `?`는 그 개념의 질문과 답, 스위치 값이 거쳐 가는 클래스를 차례로 보여 줍니다.

<table>
<tr>
<td width="33%" valign="top"><img src="Docs/Readme/lab-depth-off.webp" alt="깊이 테스트를 끈 장면. Luna와 큐브, 구가 외곽선 색으로 덮였습니다"><br><sub>깊이 테스트를 끄면 물체 다음에 그린 외곽선 껍질이 물체를 덮습니다</sub></td>
<td width="33%" valign="top"><img src="Docs/Readme/lab-mip-levels.webp" alt="GPU가 고른 밉맵 단계를 색으로 칠한 장면. 바닥이 멀어질수록 색이 바뀝니다"><br><sub>밉맵 단계를 색으로 칠하면 먼 바닥일수록 작은 그림을 읽는 것이 보입니다</sub></td>
<td width="33%" valign="top"><img src="Docs/Readme/lab-overdraw.webp" alt="오버드로우 보기. 여러 번 칠한 곳일수록 밝습니다"><br><sub>오버드로우 보기는 한 픽셀을 칠한 횟수만큼 밝아집니다</sub></td>
</tr>
<tr>
<td width="33%" valign="top"><img src="Docs/Readme/lab-instancing.webp" alt="Luna 뒤로 큐브 16,384개가 깔린 장면"><br><sub>큐브 16,384개를 그리기 명령 하나로 그립니다(인스턴싱)</sub></td>
<td width="33%" valign="top"><img src="Docs/Readme/lab-glass-depth.webp" alt="정렬하지 않고 깊이를 남긴 유리판. 빨간 판 뒤의 판이 지워졌습니다"><br><sub>정렬하지 않고 깊이까지 남기면 앞의 판 뒤에 있는 판이 지워집니다</sub></td>
<td width="33%" valign="top"><img src="Docs/Readme/lab-glass-sorted.webp" alt="먼 판부터 그린 유리판. 겹친 곳의 색이 섞여 비칩니다"><br><sub>먼 판부터 그리고 깊이를 남기지 않으면 겹친 곳의 색이 비칩니다</sub></td>
</tr>
</table>

| 묶음 | 스위치 | 확인하는 질문 |
|---|---|---|
| Depth & Culling | Depth Test | 깊이 버퍼는 무엇을 해결하나요? |
| | Object Cull · Outline culls front faces | 백페이스 컬링은 앞뒤를 어떻게 판단하나요? |
| | Frustum Culling · Freeze culling view | 절두체(프러스텀) 컬링은 어떻게 하나요? |
| Camera & Matrices | Perspective · Orthographic | 원근 투영에서 w로 나누는 이유는 무엇인가요? |
| | Near · Far | Z-fighting은 왜 생기나요? |
| | Order | 월드 행렬은 왜 S, R, T 순서로 곱하나요? |
| Anti-aliasing & Shadows | MSAA 1x · 2x · 4x · 8x | MSAA와 SSAA는 무엇이 다른가요? |
| | Shadow Map · PCF (16 taps) | 섀도 매핑에서 해상도와 PCF는 무엇을 바꾸나요? |
| | Depth Bias · Normal Bias · Slope-scaled bias | 섀도 아크네는 왜 생기고 어떻게 고치나요? |
| Shading | Lighting | Lambert와 Blinn-Phong은 무엇이 다른가요? |
| | Baked normal · Vertex normal | 뒤집은 껍질 외곽선이 모서리에서 끊기는 이유는 무엇인가요? |
| | Debug View | 렌더링 버그는 어떻게 찾나요? |
| Textures | Off · On · Show levels | 밉맵은 무엇을 해결하나요? |
| | Filter | Bilinear, Trilinear, Anisotropic 필터링은 무엇이 다른가요? |
| | sRGB texture read · sRGB target write | 감마 보정과 선형 공간 조명은 왜 필요한가요? |
| Performance | Cube field · Instancing (one draw) | 드로우 콜은 왜 비싼가요? |
| | Overdraw view · Cube field back to front | 오버드로우와 Early-Z는 무엇인가요? |
| | GPU frame · Pixel Cost | CPU 병목과 GPU 병목은 어떻게 구분하나요? |
| | Clear Cache · Prebuild All | 셰이더 컴파일 끊김은 왜 생기고 어떻게 줄이나요? |
| Blending | Glass panes · Sort back to front · Write depth | 반투명 물체는 왜 정렬해서 그리나요? |
| Background | Meadow background | 풀 수십만 포기가 있는 넓은 배경을 실시간으로 어떻게 그리나요? |
| | Split depth range | Near와 Far 평면은 깊이 정밀도에 어떤 영향을 주나요? 아주 먼 배경은 어떻게 그리나요? |
| Simulation | Shallow water · Ford · Flow rate | SPH(입자 유체)는 어떻게 움직이나요? 얕은 물에서는 무엇이 다른가요? |
| | Neighbors: Grid · All pairs | 입자 시뮬레이션에서 이웃은 어떻게 빨리 찾나요? GPU에서는 어떻게 정렬하나요? |
| | Show: Surface · Particles | 입자 유체의 표면은 어떻게 그리나요? |
| | Wall test | 물리 시뮬레이션이 맞게 돌아가는지 어떻게 확인하나요? |

큐브 16,384개를 큐브마다 따로 그리면 한 프레임의 그리기 명령이 16,419개이고, 큐브 밭을 기록하는 데 CPU 0.62 ms, 그리는 데 GPU 0.61 ms가 들었습니다. 인스턴싱하면 명령이 36개로 줄고 GPU 시간도 0.11 ms였습니다. GPU 시간은 Timestamp Query로 물 시뮬레이션, 그림자, 먼 초원, 장면, 가까운 초원, 실험실 물체, 합치기, UI 사이마다 시각을 찍어 잽니다. 같은 장면에서 픽셀마다 쓸모없는 계산을 더하는 Pixel Cost를 64로 올리면 GPU 프레임이 0.3 ms 안팎에서 4.43 ms로 늘어납니다. 이 문단의 시간은 초원 배경을 넣기 전에 잰 값입니다.

설정을 바꿔도 바로 그릴 수 있게, PSO는 셰이더 이름, 지울 면, 표본 수, 깊이, 섞기, 형식을 열쇠로 `PipelineCache`에 모아 둡니다. 처음 쓰는 설정은 그 자리에서 만드는데, 큐브 밭의 첫 PSO는 셰이더 컴파일을 합쳐 40 ms가 걸렸고 실험실 설정의 조합 322개를 미리 만드는 데는 68 ms가 걸렸습니다. 표본 수나 그림자 맵 크기처럼 GPU Resource를 다시 만들어야 하는 값은 GPU가 쉬기를 기다린 뒤 바꿉니다(`D3D12Context::ApplyLabChanges`). 텍스처는 형식을 정하지 않은(TYPELESS) Resource 하나에 sRGB로 읽는 SRV와 저장된 값 그대로 읽는 SRV를 함께 두고, 밉맵은 불러올 때 CPU에서 만듭니다.

## 코드로 그린 초원 배경

<table>
<tr>
<td width="33%" valign="top"><img src="Docs/Readme/meadow-split-on.webp" alt="초원 위의 Luna. 뒤로 오두막과 망루, 먼 산이 보입니다"><br><sub>먼 패스가 엔진의 Far 평면(100m) 너머의 산과 망루, 오두막을 그립니다</sub></td>
<td width="33%" valign="top"><img src="Docs/Readme/meadow-split-off.webp" alt="깊이 범위를 나누지 않은 초원. 100m 너머가 잘려 하늘만 보입니다"><br><sub>Split depth range를 끄면 100m 너머가 잘려 하늘만 남습니다</sub></td>
<td width="33%" valign="top"><img src="Docs/Readme/meadow-off.webp" alt="초원을 끈 장면. 지우는 색 앞에 Luna와 큐브, 구만 있습니다"><br><sub>Meadow background를 끄면 장면 뒤에 지우는 색만 남습니다</sub></td>
</tr>
</table>

웹에서 Three.js로 만든 「코드로 그린 초원」을 C++와 HLSL로 옮겨 엔진의 배경으로 그립니다. 모델 파일이나 그림 파일 없이 땅, 강과 연못, 나무, 바위, 망루와 오두막, 풀과 꽃을 모두 코드로 만듭니다. 같은 씨앗이면 웹 원본과 같은 수가 나오도록 Mulberry32 난수와 노이즈를 같은 식으로 옮겼습니다. 엔진의 원점은 초원의 흙길 위 무대에 놓이고, 실험실의 Background 묶음에서 끄고 켭니다.

- 시작할 때 CPU에서 한 번 만들어 GPU에 올리고 버립니다. Release에서 약 0.2초가 걸립니다(`MeadowWorld`).
- 풀 40만 포기(가까운 풀 30만, 먼 풀 10만), 꽃 2만 6천 포기, 잎 47,574장, 벽돌 1,942개를 인스턴싱으로 그립니다. 정점은 Input Layout 없이 Vertex Shader가 Structured Buffer에서 직접 읽습니다(Vertex Pulling).
- 풀은 카메라 주변의 반복 타일에 깔고, 땅의 높이와 종류를 베이크한 텍스처를 Vertex Shader가 읽어 땅 위에 세웁니다.
- 엔진의 그림자 맵을 초원도 읽어 캐릭터의 그림자가 흙길과 풀 위에 생깁니다. 나무와 망루의 그림자는 초원의 해에서 본 그림자 맵(2048칸, 가로세로 140m)에 따로 그립니다.

엔진의 기본 깊이 범위는 0.1\~100m입니다. 원근 투영의 깊이는 near 근처에 정밀도가 몰려, far만 늘리면 2km 떨어진 산에서 깊이 한 칸이 약 2.4m가 됩니다(D32_FLOAT). 그래서 같은 Projection에서 깊이 범위만 90m\~8km로 바꾼 먼 패스로 산과 하늘을 먼저 그리고, 깊이를 지운 뒤 장면과 가까운 초원을 엔진의 범위로 그립니다(`MeadowRenderer`). 먼 패스에서는 2km의 깊이 한 칸이 약 3mm입니다. 두 범위가 겹치는 90\~100m에는 틈이 생기지 않고, 반투명한 물만 먼 패스에서 버려 두 번 섞이지 않게 합니다. 하늘은 깊이 1.0에 그려 아무것도 그리지 않은 곳만 칠합니다.

Luna와 큐브, 구를 놓은 장면을 1280×720, MSAA 4배로 그리면 GPU 프레임 3.62 ms 가운데 먼 초원이 1.69 ms, 가까운 초원이 1.02 ms, 두 그림자 맵이 0.33 ms였습니다(그리기 명령 57개, 삼각형 397만 개).

## 여울의 얕은 물 시뮬레이션

![징검다리 돌 사이로 물이 흘러내리고, 돌 뒤에 흰 거품이 이는 여울의 움직이는 그림](Docs/Readme/water-flow.webp)

<sub>엔진 화면을 0.1초마다 찍어 이은 움직이는 그림입니다.</sub>

초원의 흙길이 강을 건너는 여울에서, 강을 따라 16m, 가로 10m 구간의 물을 GPU에서 움직입니다. 물을 같은 부피(1.57L)의 입자 18,835개로 나누고, 입자 하나를 물기둥으로 보는 얕은 물 방정식을 SPH(Smoothed Particle Hydrodynamics)로 풉니다. 이웃 입자의 부피를 커널(Wendland C2, 반지름 0.25m)로 더하면 그 자리의 깊이가 되고, 깊이가 다른 만큼 압력이 깊은 곳에서 얕은 곳으로 밉니다. 실험실의 Simulation 묶음에서 끄고 켭니다.

<table>
<tr>
<td width="33%" valign="top"><img src="Docs/Readme/water-surface.webp" alt="위에서 본 여울. 징검다리 돌 사이로 물이 지나고 돌 아래쪽에 거품이 보입니다"><br><sub>Surface · 입자에서 구한 수면 격자를 툰 셰이딩으로 칠합니다</sub></td>
<td width="33%" valign="top"><img src="Docs/Readme/water-particles.webp" alt="같은 여울을 입자로 그린 화면. 파란 점이 구간을 채우고 돌 옆의 입자가 노랗습니다"><br><sub>Particles · 물을 나눈 입자입니다. 빠를수록 희고, 거품이 인 입자는 노랗습니다</sub></td>
<td width="33%" valign="top"><img src="Docs/Readme/water-wall.webp" alt="초원에 놓인 곧은 수로. 오른쪽 벽 앞의 물이 한 단 높습니다"><br><sub>Wall test · 벽에 부딪힌 물이 한 단 높아져 상류로 되돌아갑니다</sub></td>
</tr>
</table>

- 바닥은 초원의 땅 Mesh와 같은 삼각형으로 높이를 구하고 징검다리 돌의 윗면을 얹어, 물가가 화면의 땅과 맞닿습니다(`FluidBed`). 처음 입자는 깊이만큼 오차 확산으로 놓습니다(`FluidSeeder`).
- 구간의 양 끝은 이어 붙여 하류로 빠진 물이 상류로 다시 들어옵니다. 양 끝의 1.5m 띠만 실험실의 Flow rate(기본 0.6 m³/s)에 맞춰 흐름 쪽으로 끌어당깁니다.
- 1/120초 걸음을 한 Frame에 4번까지 갑니다. 걸음마다 입자를 0.25m 칸의 순서로 늘어세우고(InterlockedAdd로 세기 → Prefix Sum → 옮기기), 주변 3×3칸의 입자만 이웃으로 봅니다(`FluidSimulation`, `Fluid.hlsl`).
- 수면은 0.125m 격자(129×81점)의 점마다 주변 입자를 모아 깊이, 흐름, 거품을 구하고, 가까운 초원 패스가 Height Field로 이어 그립니다. 깊이와 빛, 하늘의 반사를 몇 단계 색으로 끊고, 흐름을 따라 떠내려가는 노이즈로 물결 줄과 거품 무늬를 움직입니다. 거품은 빠르고 얕은 곳(Froude 수), 물이 돌을 타고 오르는 곳, 소용돌이가 이는 곳에 생깁니다.

입자 18,835개의 모든 쌍을 견주면 한 걸음에 3억 5천만 번입니다. 칸으로 찾으면 반지름 안의 이웃이 평균 62개이고, 한 걸음에 0.39\~0.49 ms가 걸렸습니다. 모든 쌍을 Group Shared Memory에 256개씩 올려 견주는 All pairs는 4.36\~4.76 ms로 약 10배였습니다. 여울 앞에서 1280×720, MSAA 4배로 그리면 GPU 프레임 2.37 ms 가운데 물 시뮬레이션이 0.49 ms, 가까운 초원과 물이 1.35 ms였습니다(Radeon RX 7600).

계산이 맞는지는 답을 식으로 아는 장면으로 확인합니다. 벽 시험은 길이 24m의 수로에서 깊이 0.46m의 물을 2m/s로 벽에 부딪히게 합니다. 멈춘 물은 한 단(Bore) 높아져 상류로 되돌아가고, 단 앞뒤로 질량과 운동량이 보존된다는 두 식을 풀면 벽 앞 깊이는 0.9639m입니다. 2.5초에 벽 앞 0.5\~2m의 깊이를 재면 0.9641m로 0.02% 차이였습니다. Debug 빌드에서 D3D12 디버그 레이어를 켜고 모든 스위치를 바꿔 봐도 경고나 오류는 나오지 않았습니다.

## 물음표에서 클래스 카드까지

![에디터의 물음표를 누르면 그림자 기능이 거쳐 가는 클래스가 순서대로 나오고, ShadowMap을 누르면 그 카드가 열리는 움직이는 그림](Docs/Readme/guide-flow.webp)

<sub>엔진을 실행해 찍은 화면 세 장을 이어 만든 움직이는 그림입니다.</sub>

에디터 곳곳의 `?`를 누르면 그 기능이 거쳐 가는 클래스를 순서대로 보여 주고, 클래스를 누르면 카드가 열립니다. 카드에는 그림과 하는 일, 없으면 생기는 문제, 지금의 한계, 언리얼에서 같은 역할을 하는 부분이 들어 있습니다.

<table>
<tr>
<td width="50%"><img src="Docs/Readme/guide-home.webp" alt="도감 첫 화면 · 기능, 단계, 클래스 카드"><br><sub>첫 화면 · 기능과 단계, 클래스 카드</sub></td>
<td width="50%"><img src="Docs/Readme/guide-stage.webp" alt="도감의 단계 화면 · 만든 것과 확인한 것, 커밋과 그때 생긴 클래스"><br><sub>단계 화면 · 만든 것과 확인한 것, 커밋과 그때 생긴 클래스</sub></td>
</tr>
</table>

내용은 모두 [`Assets/Guide/EngineGuide.json`](Assets/Guide/EngineGuide.json) 한 파일에 있습니다. `python Tools/Guide/check_guide.py`가 카드에 적은 파일 · 함수 · 클래스와 단계에 적은 커밋 번호 · 제목 · 날짜가 코드와 git 기록에 맞는지 검사합니다.

## 코드 구조

역할마다 `final` 클래스 하나를 두고, 클래스마다 도감 카드 한 장을 씁니다. C++ 파일은 저장소 맨 위 폴더에 있습니다.

```mermaid
flowchart LR
    main["main<br/>Win32Window · Timer"] --> ctx["D3D12Context<br/>초기화와 한 프레임"]
    ctx --> gpu["GPU 준비<br/>D3D12DeviceResources<br/>D3D12CommandContext<br/>D3D12SwapChain"]
    ctx --> target["SceneTarget<br/>MSAA 4배 색과 깊이"]
    ctx --> res["ResourceManager<br/>모델 · 텍스처 · 그림체 값"]
    ctx --> renderer["SceneRenderer<br/>장면 그리기"]
    ctx --> imgui["ImGuiLayer<br/>편집기 그리기"]
    ctx --> editor["SceneEditor<br/>편집기"]
    ctx --> lab["GraphicsLab<br/>실험실 스위치 22개"]
    ctx --> meadow["MeadowRenderer<br/>코드로 그린 초원"]
    meadow --> meadowParts["MeadowWorld · MeadowResources<br/>MeadowPipelines · Meadow.hlsl"]
    ctx --> fluid["FluidSimulation<br/>여울의 얕은 물"]
    fluid --> fluidParts["FluidSceneBuilder · FluidBed · FluidSeeder<br/>FluidPipelines · Fluid.hlsl"]
    renderer --> frame["SceneVisibility · SceneConstants<br/>ShadowCamera · ShadowMap"]
    renderer --> passes["ShadowPass · ToonPass · OutlinePass<br/>CubeFieldPass · GlassPass"]
    renderer --> cache["PipelineCache<br/>설정마다 PSO"]
    editor --> panels["CreatePanel · HierarchyPanel<br/>InspectorPanel · StylePanel<br/>ViewportHelpBar"]
    editor --> tools["TransformGizmo · ViewportPicker<br/>EditorCameraController"]
    editor --> guide["EngineGuideWindow<br/>엔진 도감"]
```

<details>
<summary>묶음 32개와 카드 150장 전체 보기</summary>

| 묶음 | 카드 |
|---|---|
| 시작과 입력 | `main` · `Win32Window` · `Timer` · `Input` |
| GPU 준비 | `D3D12DeviceResources` · `D3D12CommandContext` · `D3D12Fence` · `GpuBarrier` |
| 디스크립터 | `DescriptorHeap` · `TextureHeap` · `ImGuiDescriptorAllocator` |
| 화면과 깊이 | `D3D12SwapChain` · `SceneTarget` · `DepthBuffer` · `RenderArea` |
| 한 프레임 그리기 | `D3D12Context` · `SceneRenderer` · `SceneVisibility` · `SceneCuller` · `SceneConstants` · `RenderStatistics` |
| 그림자 | `ShadowPass` · `ShadowMap` · `ShadowCamera` · `ShadowSettings` |
| 그리기 패스 | `ToonPass` · `OutlinePass` · `OutlineNormalBaker` |
| 셰이더와 PSO | `Shader.hlsl` · `ShaderCompiler` · `D3D12RootSignature` · `D3D12Pipeline` · `ShaderLibrary` · `PipelineCache` · `VertexLayout` |
| GPU에 올리는 재료 | `Mesh` · `GpuBuffer` · `FrameConstantBuffer` · `Texture` · `GpuTexture` · `TextureUploader` · `MipChainBuilder` |
| 모델 파일 읽기 | `ModelLoader` · `GltfModelReader` · `GltfPrimitiveReader` · `GltfFile` · `ImageLoader` |
| 모델 | `ResourceManager` · `Model` · `PrimitiveGeometry` |
| 툰 재질과 빛 | `Material` · `MaterialStyleLibrary` · `SceneLighting` |
| 그림체 파일 | `MaterialStyleFileReader` · `MaterialStyleFileWriter` · `PandoraStyleImporter` |
| 장면 | `Scene` · `GameObject` · `Transform` |
| 장면 파일 | `SceneSerializer` · `SceneFileReader` · `SceneFileWriter` |
| 보는 눈과 판정 | `Camera` · `Frustum` · `Ray` · `AABB` |
| 편집기 뼈대 | `SceneEditor` · `EditorSelection` · `EditorLayout` · `ImGuiLayer` |
| 편집기 조작 | `EditorCameraController` · `TransformGizmo` · `ViewportPicker` |
| 편집기 패널 | `CreatePanel` · `HierarchyPanel` · `InspectorPanel` · `StylePanel` · `ViewportHelpBar` |
| 엔진 도감 | `EngineGuideWindow` · `EngineGuide` · `EngineGuideReader` · `GuideNavigation` · `GuideTheme` · `GuidePictureRenderer` |
| 도감 화면 | `GuideHelpButton` · `GuideNavigationBar` · `GuideHomePage` · `GuideCardPage` · `GuideFeaturePage` · `GuideStagePage` · `GuideCardGrid` · `GuideLinkButtons` |
| 그래픽스 실험실 | `GraphicsLab` · `CubeFieldPass` · `GlassPass` · `GpuTimer` |
| 실험실: 깊이와 카메라 | `DepthTestSwitch` · `FaceCullSwitch` · `FrustumCullSwitch` · `ProjectionSwitch` · `ClipPlaneSwitch` · `TransformOrderSwitch` |
| 실험실: 안티앨리어싱과 그림자 | `MsaaSwitch` · `ShadowMapSwitch` · `ShadowBiasSwitch` |
| 실험실: 셰이딩과 텍스처 | `LightingModelSwitch` · `OutlineNormalSwitch` · `DebugViewSwitch` · `MipmapSwitch` · `TextureFilterSwitch` · `SrgbSwitch` |
| 실험실: 성능과 섞기 | `InstancingSwitch` · `OverdrawSwitch` · `GpuTimingSwitch` · `PsoWarmupSwitch` · `TransparencySwitch` |
| 실험실: 배경 | `MeadowSwitch` |
| 실험실: 시뮬레이션 | `FluidSwitch` |
| 초원 만들기 | `MeadowRandom` · `MeadowNoise` · `MeadowLayout` · `MeadowTerrain` · `MeadowShapes` · `MeadowMeshBuilder` · `MeadowPlants` · `MeadowLeafList` · `MeadowBuildings` · `MeadowWorld` |
| 초원 그리기 | `MeadowSpace` · `MeadowSunlight` · `MeadowSunCamera` · `MeadowResources` · `MeadowPipelines` · `MeadowRenderer` · `Meadow.hlsl` |
| 얕은 물 시뮬레이션 | `FluidSection` · `FluidBed` · `FluidSeeder` · `FluidSceneBuilder` · `FluidSimulation` · `FluidPipelines` · `Fluid.hlsl` |
| 값만 담는 파일 | `D3D12Config` · `RenderPassContext` · `ModelData` · `MaterialStyle` · `SceneData` · `EngineGuideData` · `LabValues` · `FluidParticle` |

</details>

클래스를 나눌 때마다 이전 빌드와 같은 순서로 실행해, 화면의 모든 픽셀과 저장한 파일이 같은지 비교했습니다.

## 빌드와 실행

1. Windows 10/11 x64와 DirectX 12를 지원하는 GPU, Visual Studio 2022(「C++를 사용한 데스크톱 개발」, v143 도구 집합, Windows SDK)가 필요합니다.
2. `DirectX12_Study.sln`을 열고 `x64`의 `Debug` 또는 `Release`로 빌드한 뒤 실행합니다. 프로젝트 이름(DirectX12_Study)은 공부용으로 시작할 때의 이름입니다.
3. 엔진은 `Shader.hlsl`, `Meadow.hlsl`, `Fluid.hlsl`과 `Assets/`를 현재 폴더에서 읽습니다. Visual Studio에서 실행하면 프로젝트 폴더가 현재 폴더가 됩니다. exe를 직접 실행할 때는 저장소 맨 위 폴더에서 실행합니다.
4. 처음에는 물체가 없고 뒤에 초원만 보입니다. 왼쪽 Create 패널에서 Cube, Sphere, Plane을 만들거나, `Assets/Models` 아래의 glTF(예: TestCube)를 골라 Add로 놓습니다. Save Scene과 Load Scene은 `Scenes/Scene.json`을 씁니다.

Luna 모델은 저장소에 넣지 않았습니다(`.gitignore`). 원본 블렌드 파일이 있을 때 [`Tools/Blender/export_luna.py`](Tools/Blender/export_luna.py)로 `Assets/Models/Luna`에 T 포즈 glTF를 내보냅니다.

## 조작

| 입력 | 동작 |
|---|---|
| 오른쪽 버튼을 누른 채 마우스 이동 | 둘러보기 |
| 오른쪽 버튼을 누른 채 `W` `A` `S` `D` | 앞뒤와 옆으로 이동 |
| 왼쪽 클릭 | 물체 고르기(빈 곳을 누르면 선택 해제) |
| `W` / `E` / `R` | 기즈모를 이동 / 회전 / 크기로 바꾸기 |
| `Delete` | 고른 물체 지우기 |
| `?` 버튼 | 그 기능의 도감 페이지 열기 |
| 아래 막대의 `Lab` | 그래픽스 실험실 창 열고 닫기 |
| 아래 막대의 `Guide` | 도감 첫 화면 열기 |
| `Esc` | 도감 닫기 |

## 폴더

```text
Assets/Guide/EngineGuide.json        도감의 카드, 기능, 단계
Assets/Styles/PandoraStyle.json      재질마다 그림체 값
Assets/Models/TestCube/              시험용 glTF
Assets/Textures/LabChecker.png       실험실의 체크무늬 바닥 그림
Shader.hlsl                          화면, 외곽선, 그림자 셰이더
Meadow.hlsl                          코드로 그린 초원 셰이더
Fluid.hlsl                           여울의 얕은 물 Compute Shader
Tools/Blender/                       Luna 내보내기, 관문 1 비교 렌더, 시험 큐브 만들기
Tools/Guide/check_guide.py           도감이 코드와 git 기록에 맞는지 검사
Tools/Unity/PandoraStyleImporter.cs  그림체 파일을 Unity 재질에 넣기
ThirdParty/                          Dear ImGui, ImGuizmo, nlohmann/json
Docs/Readme/                         이 문서의 그림
```

## 다음 단계

7단계 스레드 → 8단계 라이브 링크 → 9단계 뼈 애니메이션 → 10단계 표정 → 11단계 방 하나 → 12단계 대화 장면 순서로 이어 갑니다.

7단계에서는 패스마다 명령 리스트를 여러 스레드에서 기록하고, 모델과 텍스처를 뒤에서 불러옵니다. 8단계에서는 엔진 안의 TCP 서버와 블렌더 애드온을 이어, 블렌더에서 바꾼 위치와 그림체 값이 엔진 화면에 바로 보이게 합니다.

화면이 바뀌는 단계는 지금까지처럼 Pandora Arena의 화면과 나란히 놓고 확인한 뒤 넘어갑니다. 7단계는 물체가 많은 장면에서 한 프레임의 CPU 시간이 줄었는지 재고, 8단계는 블렌더를 껐다 켜도 엔진이 멈추지 않고 다시 연결되는지 확인합니다.

## 외부 라이브러리와 자료

| 이름 | 쓰는 곳 | 라이선스 |
|---|---|---|
| [Dear ImGui](https://github.com/ocornut/imgui) | 에디터와 도감 화면 | MIT · [`ThirdParty/imgui/LICENSE.txt`](ThirdParty/imgui/LICENSE.txt) |
| [ImGuizmo](https://github.com/CedricGuillemet/ImGuizmo) | 이동 · 회전 · 크기 기즈모 | MIT · [`ThirdParty/imguizmo/LICENSE.txt`](ThirdParty/imguizmo/LICENSE.txt) |
| [nlohmann/json](https://github.com/nlohmann/json) | 장면, 도감, 그림체 파일 읽고 쓰기 | MIT · [`ThirdParty/json/LICENSE.txt`](ThirdParty/json/LICENSE.txt) |
| 인물 Luna | 화면의 캐릭터 | 모델 생성 Tripo AI, 뼈대 AccuRig. 저장소에는 넣지 않았습니다 |

엔진 화면은 1280×720으로 실행해 찍었습니다. Unity 화면은 Pandora Arena의 셰이더와 재질을 복사한 임시 프로젝트에서 그렸고, 2단 명암 그래프는 셰이더의 식을 계산해 그렸습니다.
