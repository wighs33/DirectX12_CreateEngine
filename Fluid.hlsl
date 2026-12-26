// 얕은 물 입자(Shallow Water SPH)를 Compute Shader로 움직입니다.
// 입자 하나는 같은 부피(V)를 나눠 가진 물기둥이고, 물이 흐르는 평면(구간 좌표 u, v) 위만 움직입니다.
// 물의 깊이는 이웃 입자의 부피를 커널로 모아 셉니다. 물은 깊은 곳에서 얕은 곳으로 밀려 나갑니다(압력).
// 한 걸음 : 칸 비우기 -> 칸마다 입자 세기 -> 칸의 시작 자리(Prefix Sum) -> 칸 순서로 옮기기 -> 깊이 -> 힘과 이동.

static const float Pi = 3.14159265f;
static const uint ThreadCount = 256;
static const uint ScanThreadCount = 1024;
// 압력과 점성을 나눌 때 쓰는 가장 얕은 깊이입니다. 물가의 아주 얇은 물에서 값이 튀지 않게 합니다.
static const float MinDepth = 0.01f;
// 바닥 마찰을 나눌 때 쓰는 가장 얕은 깊이입니다.
static const float FrictionDepth = 0.02f;
// 입자가 낼 수 있는 가장 빠른 속도(m/s)입니다. 계산이 틀어져도 입자가 튀어 나가지 않게 막습니다.
static const float MaxSpeed = 6.0f;
// 벽에서 입자를 떼어 두는 거리입니다.
static const float WallMargin = 0.005f;

// boundaryFlags의 칸입니다. C++의 FluidBoundary와 같습니다.
static const uint PeriodicU = 1;
static const uint PeriodicV = 2;
static const uint WallsU = 4;
static const uint WallsV = 8;

// 장면이 바뀔 때만 바뀌는 값과 Frame마다 바꾸는 흐름의 값입니다. C++의 FluidConstants와 배치가 같습니다.
cbuffer FluidConstants : register(b0)
{
    // 구간의 왼쪽 아래 자리와 길이입니다. 칸 한 변은 커널 반지름과 같습니다.
    float2 domainMin;
    float2 domainSize;
    uint gridColumns;
    uint gridRows;
    uint particleCount;
    uint cellTotal;
    float kernelRadius;
    float particleVolume;
    float gravity;
    float timeStep;
    // 바닥 높이 격자의 첫 칸 자리와 칸 간격, 칸 수입니다.
    float2 bedOrigin;
    float bedSpacing;
    uint bedColumns;
    uint bedRows;
    uint boundaryFlags;
    // 인공 점성(Monaghan)의 세기와 바닥 마찰 계수입니다.
    float viscosity;
    float friction;
    // 이어 붙인 양 끝의 띠 너비와, 그 안에서 흐름 쪽으로 끌어당기는 세기(1/초)입니다.
    float bandWidth;
    float bandRate;
    // 거품이 1초에 줄어드는 비율입니다.
    float foamDecay;
    uint stoneCount;
    // 수면 격자의 칸 수와 간격입니다.
    uint surfaceColumns;
    uint surfaceRows;
    float surfaceSpacing;
    uint flowColumns;
    // 돌 하나에 두 칸 : (가운데 u, v, 반지름 u, v), (돌린 각도의 cos, sin, 0, 0)
    float4 stones[16];
    // u를 flowColumns 토막으로 나눈 곳마다 흐름의 속도(m/s)입니다. 한 칸에 넷씩 담습니다.
    float4 flowSpeeds[32];
};

// 걸음마다 바뀌는 값입니다. Buffer 없이 Root Signature에 바로 담깁니다.
cbuffer FluidStepBuffer : register(b1)
{
    // 처음 몇 초 동안 모든 입자의 속도를 흐름 쪽으로 끌어당기는 세기(1/초)입니다.
    float settleRate;
    float stepTime;
    uint stepIndex;
    uint stepPadding;
};

// C++의 FluidParticle과 배치가 같습니다.
struct FluidParticle
{
    float2 position;
    float2 velocity;
    // 이웃에서 센 물의 깊이입니다.
    float depth;
    // 입자가 선 자리의 바닥 높이입니다. 그릴 때 수면 높이(바닥 + 깊이)를 구합니다.
    float bed;
    float foam;
    float neighbors;
};

// C++의 FluidSurfacePoint, Meadow.hlsl의 FluidSurfacePoint와 배치가 같습니다.
struct FluidSurfacePoint
{
    float elevation;
    float depth;
    float2 velocity;
    float foam;
    float bed;
    float2 padding;
};

// 입자는 두 벌을 오갑니다. A는 걸음이 끝난 자리, B는 칸 순서로 늘어선 자리입니다.
RWStructuredBuffer<FluidParticle> particlesA : register(u0);
RWStructuredBuffer<FluidParticle> particlesB : register(u1);
// 칸마다 든 입자 수와, 칸 순서로 늘어섰을 때 그 칸이 시작하는 자리입니다.
RWStructuredBuffer<uint> cellCounts : register(u2);
RWStructuredBuffer<uint> cellStarts : register(u3);
// 입자마다 (든 칸, 그 칸 안에서 몇 번째인지)입니다.
RWStructuredBuffer<uint2> particleCells : register(u4);
RWStructuredBuffer<FluidSurfacePoint> surfacePoints : register(u5);
StructuredBuffer<float> bedHeights : register(t0);

groupshared uint scanSums[ScanThreadCount];
groupshared float2 sharedPositions[ThreadCount];
groupshared float2 sharedVelocities[ThreadCount];
groupshared float sharedDepths[ThreadCount];

bool HasFlag(uint flag)
{
    return (boundaryFlags & flag) != 0;
}

float KernelScale()
{
    return 7.0f / (Pi * kernelRadius * kernelRadius);
}

// 2차원 Wendland C2 커널입니다. 가운데가 가장 크고 kernelRadius에서 0이 되며, 넓이로 적분하면 1입니다.
float KernelValue(float distance)
{
    const float q = distance / kernelRadius;
    const float a = 1.0f - q;
    return KernelScale() * a * a * a * a * (1.0f + 4.0f * q);
}

// 거리가 늘 때 커널이 줄어드는 기울기(dW/dr)입니다. 늘 0 이하입니다.
float KernelSlope(float distance)
{
    const float q = distance / kernelRadius;
    const float a = 1.0f - q;
    return KernelScale() * (-20.0f * q * a * a * a) / kernelRadius;
}

// 다른 입자에서 이 입자로 가는 벡터입니다. 이어 붙인 축은 더 가까운 쪽으로 잽니다.
float2 Separation(float2 position, float2 other)
{
    float2 offset = position - other;
    if (HasFlag(PeriodicU))
    {
        offset.x -= domainSize.x * round(offset.x / domainSize.x);
    }
    if (HasFlag(PeriodicV))
    {
        offset.y -= domainSize.y * round(offset.y / domainSize.y);
    }
    return offset;
}

int2 CellOf(float2 position)
{
    const int2 cell = (int2)floor((position - domainMin) / kernelRadius);
    return clamp(cell, int2(0, 0), int2((int)gridColumns, (int)gridRows) - 1);
}

// 이웃한 칸의 번호입니다. 이어 붙인 축은 반대쪽 끝으로 넘어가고, 막힌 축의 밖은 없습니다.
bool FindCell(int2 cell, int2 offset, out uint index)
{
    const int2 size = int2((int)gridColumns, (int)gridRows);
    int2 neighbor = cell + offset;
    // 이웃은 한 칸 밖까지만 보므로 크기를 더한 뒤 나머지를 구하면 늘 0 이상입니다.
    if (HasFlag(PeriodicU))
    {
        neighbor.x = (int)((uint)(neighbor.x + size.x) % gridColumns);
    }
    if (HasFlag(PeriodicV))
    {
        neighbor.y = (int)((uint)(neighbor.y + size.y) % gridRows);
    }
    const bool isInside = all(neighbor >= 0) && all(neighbor < size);
    index = isInside ? (uint)(neighbor.y * size.x + neighbor.x) : 0;
    return isInside;
}

float BedAt(int column, int row)
{
    const int columns = (int)bedColumns;
    if (HasFlag(PeriodicU))
    {
        // 바닥을 읽는 자리는 구간 안이나 한 칸 밖이므로 칸 수를 더하면 늘 0 이상입니다.
        column = (int)((uint)(column + columns) % bedColumns);
    }
    else
    {
        column = clamp(column, 0, columns - 1);
    }
    row = clamp(row, 0, (int)bedRows - 1);
    return bedHeights[row * columns + column];
}

// 바닥의 높이(x)와 u, v 방향 기울기(y, z)입니다. 이웃한 네 칸을 섞습니다.
float3 SampleBed(float2 position)
{
    const float2 t = (position - bedOrigin) / bedSpacing;
    const float2 base = floor(t);
    const float2 f = t - base;
    const int2 cell = (int2)base;
    const float a = BedAt(cell.x, cell.y);
    const float b = BedAt(cell.x + 1, cell.y);
    const float c = BedAt(cell.x, cell.y + 1);
    const float d = BedAt(cell.x + 1, cell.y + 1);
    const float height = lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
    const float slopeU = lerp(b - a, d - c, f.y) / bedSpacing;
    const float slopeV = lerp(c - a, d - b, f.x) / bedSpacing;
    return float3(height, slopeU, slopeV);
}

// u 자리의 흐름 속도입니다.
float FlowSpeedAt(float u)
{
    const float amount = saturate((u - domainMin.x) / domainSize.x);
    const uint index = min((uint)(amount * flowColumns), flowColumns - 1);
    const float4 packed = flowSpeeds[index >> 2];
    const uint lane = index & 3;
    return lane == 0 ? packed.x : (lane == 1 ? packed.y : (lane == 2 ? packed.z : packed.w));
}

// ---------------------------------------------------------------------------
// 깊이 : 이웃의 부피를 커널로 모읍니다. 벽 너머에 비친 입자도 셉니다.
// ---------------------------------------------------------------------------

void AddDepth(float2 position, float2 other, inout float depth, inout float count)
{
    const float2 offset = Separation(position, other);
    const float squared = dot(offset, offset);
    if (squared < kernelRadius * kernelRadius)
    {
        depth += KernelValue(sqrt(squared));
        count += 1.0f;
    }
}

// 벽 가까이는 벽 너머에 이웃이 없어 깊이가 모자랍니다. 벽에 비친 입자를 더해 그만큼을 채웁니다.
void AddDepthWithMirrors(float2 position, float2 other, inout float depth, inout float count)
{
    AddDepth(position, other, depth, count);
    if (HasFlag(WallsU))
    {
        AddDepth(position, float2(2.0f * domainMin.x - other.x, other.y), depth, count);
        AddDepth(position, float2(2.0f * (domainMin.x + domainSize.x) - other.x, other.y), depth, count);
    }
    if (HasFlag(WallsV))
    {
        AddDepth(position, float2(other.x, 2.0f * domainMin.y - other.y), depth, count);
        AddDepth(position, float2(other.x, 2.0f * (domainMin.y + domainSize.y) - other.y), depth, count);
    }
}

// ---------------------------------------------------------------------------
// 힘 : 깊이가 다른 만큼 미는 압력과, 서로 다가오는 입자를 늦추는 인공 점성입니다.
// 압력 P = g h^2 / 2, 밀도 = h로 두면 입자 i의 가속도는 -g V Σ ∇W_ij가 됩니다. 주고받는 힘이 같아 운동량이 보존됩니다.
// ---------------------------------------------------------------------------

void AddForce(
    float2 position,
    float2 velocity,
    float depth,
    float waveSpeed,
    float2 otherPosition,
    float2 otherVelocity,
    float otherDepth,
    inout float2 pressure,
    inout float2 viscous,
    inout float swirl)
{
    const float2 offset = Separation(position, otherPosition);
    const float squared = dot(offset, offset);
    const float radiusSquared = kernelRadius * kernelRadius;
    if (squared >= radiusSquared || squared < 1e-12f)
    {
        return;
    }
    const float distance = sqrt(squared);
    const float2 gradient = KernelSlope(distance) * offset / distance;
    pressure += gradient;

    // 이웃과 속도가 엇갈린 만큼(Vorticity)입니다. 이웃이 맡은 넓이(V / h)로 무게를 줍니다. 돌 뒤의 소용돌이에서 커집니다.
    const float2 relative = otherVelocity - velocity;
    swirl += (relative.x * gradient.y - relative.y * gradient.x) / otherDepth;

    // 서로 다가오는 입자만 늦춥니다. 물결의 속도(sqrt(g h))에 비례하게 걸어 충격파가 떨리지 않게 합니다.
    const float approach = dot(velocity - otherVelocity, offset);
    if (approach < 0.0f)
    {
        const float meanDepth = 0.5f * (depth + otherDepth);
        const float meanSpeed = 0.5f * (waveSpeed + sqrt(gravity * otherDepth));
        const float closing = kernelRadius * approach / (squared + 0.01f * radiusSquared);
        viscous += (-viscosity * meanSpeed * closing / meanDepth) * gradient;
    }
}

// 벽에 비친 입자는 벽에 수직인 속도가 반대입니다. 벽으로 다가오는 물을 벽이 되밀어 냅니다.
void AddForceWithMirrors(
    float2 position,
    float2 velocity,
    float depth,
    float waveSpeed,
    float2 otherPosition,
    float2 otherVelocity,
    float otherDepth,
    inout float2 pressure,
    inout float2 viscous,
    inout float swirl)
{
    const float flooredDepth = max(otherDepth, MinDepth);
    AddForce(position, velocity, depth, waveSpeed, otherPosition, otherVelocity, flooredDepth, pressure, viscous, swirl);
    if (HasFlag(WallsU))
    {
        const float2 flipped = float2(-otherVelocity.x, otherVelocity.y);
        AddForce(position, velocity, depth, waveSpeed,
            float2(2.0f * domainMin.x - otherPosition.x, otherPosition.y), flipped, flooredDepth, pressure, viscous, swirl);
        AddForce(position, velocity, depth, waveSpeed,
            float2(2.0f * (domainMin.x + domainSize.x) - otherPosition.x, otherPosition.y), flipped, flooredDepth, pressure, viscous, swirl);
    }
    if (HasFlag(WallsV))
    {
        const float2 flipped = float2(otherVelocity.x, -otherVelocity.y);
        AddForce(position, velocity, depth, waveSpeed,
            float2(otherPosition.x, 2.0f * domainMin.y - otherPosition.y), flipped, flooredDepth, pressure, viscous, swirl);
        AddForce(position, velocity, depth, waveSpeed,
            float2(otherPosition.x, 2.0f * (domainMin.y + domainSize.y) - otherPosition.y), flipped, flooredDepth, pressure, viscous, swirl);
    }
}

// 막힌 축에서 입자를 구간 안에 두고, 벽을 향하는 속도를 없앱니다.
void KeepInside(inout float position, inout float velocity, float low, float high)
{
    if (position < low + WallMargin)
    {
        position = low + WallMargin;
        velocity = max(velocity, 0.0f);
    }
    else if (position > high - WallMargin)
    {
        position = high - WallMargin;
        velocity = min(velocity, 0.0f);
    }
}

// 돌의 단단한 속입니다. 들어온 입자를 돌의 가장자리로 밀어내고, 돌을 향하는 속도를 없앱니다.
// 돌의 바깥쪽은 바닥 높이에 담긴 돌의 윗면이 부드럽게 밀어냅니다. 이것은 그래도 들어온 입자만 붙잡습니다.
void PushOutOfStones(inout float2 position, inout float2 velocity)
{
    for (uint stone = 0; stone < stoneCount; ++stone)
    {
        const float4 shape = stones[stone * 2];
        const float2 turn = stones[stone * 2 + 1].xy;
        const float2 side = float2(-turn.y, turn.x);
        const float2 offset = position - shape.xy;
        const float2 local = float2(dot(offset, turn), dot(offset, side));
        const float reach = length(local / shape.zw);
        if (reach >= 1.0f || reach < 1e-5f)
        {
            continue;
        }
        const float2 edge = local / reach;
        const float2 normalLocal = normalize(edge / (shape.zw * shape.zw));
        position = shape.xy + edge.x * turn + edge.y * side;
        const float2 normal = normalLocal.x * turn + normalLocal.y * side;
        const float inward = dot(velocity, normal);
        if (inward < 0.0f)
        {
            velocity -= inward * normal;
        }
    }
}

// 모은 압력과 점성에 바닥의 기울기, 마찰, 흐름 쪽으로 끌어당기는 힘을 더해 한 걸음 옮깁니다.
// 속도를 먼저 바꾸고 바뀐 속도로 자리를 옮깁니다(Symplectic Euler).
void Integrate(uint index, FluidParticle self, float2 pressure, float2 viscous, float swirl)
{
    const float depth = max(self.depth, MinDepth);
    const float3 bed = SampleBed(self.position);
    float2 acceleration =
        -gravity * particleVolume * pressure -
        particleVolume * viscous -
        gravity * bed.yz;

    // 바닥이 물을 붙잡습니다. 얕을수록 세게 붙잡습니다.
    const float speed = length(self.velocity);
    acceleration -= friction * speed * self.velocity / max(depth, FrictionDepth);

    // 처음에는 모든 입자를, 그 뒤에는 이어 붙인 양 끝의 띠만 흐름 쪽으로 끌어당깁니다.
    // 띠가 하류로 빠져나간 물을 다시 상류로 밀어 넣는 펌프입니다.
    float pull = settleRate;
    if (bandRate > 0.0f)
    {
        const float center = domainMin.x + 0.5f * domainSize.x;
        const float fromEnd = 0.5f * domainSize.x - abs(self.position.x - center);
        pull += bandRate * (1.0f - smoothstep(0.0f, bandWidth, fromEnd));
    }
    const float2 target = float2(FlowSpeedAt(self.position.x), 0.0f);
    // 끌어당기는 힘은 다음 속도로 풀어(암시적) 세기가 커도 속도가 목표를 넘어 흔들리지 않습니다.
    float2 velocity = (self.velocity + timeStep * (acceleration + pull * target)) / (1.0f + timeStep * pull);
    const float newSpeed = length(velocity);
    if (newSpeed > MaxSpeed)
    {
        velocity *= MaxSpeed / newSpeed;
    }

    float2 position = self.position + velocity * timeStep;
    const float2 domainMax = domainMin + domainSize;
    if (HasFlag(PeriodicU))
    {
        position.x = domainMin.x + (position.x - domainMin.x) - domainSize.x * floor((position.x - domainMin.x) / domainSize.x);
    }
    else
    {
        KeepInside(position.x, velocity.x, domainMin.x, domainMax.x);
    }
    if (HasFlag(PeriodicV))
    {
        position.y = domainMin.y + (position.y - domainMin.y) - domainSize.y * floor((position.y - domainMin.y) / domainSize.y);
    }
    else
    {
        KeepInside(position.y, velocity.y, domainMin.y, domainMax.y);
    }
    PushOutOfStones(position, velocity);

    // 거품은 세 곳에서 생기고 1초쯤 지나면 사라집니다.
    // 물결보다 빨리 흐르는 물(Froude 수가 1을 넘는 곳), 돌의 비탈을 거슬러 오르는 물, 돌 뒤에서 소용돌이치는 물(1초에 1.2바퀴 넘게 도는 곳)입니다.
    const float froude = speed / sqrt(gravity * depth);
    const float climb = saturate(dot(self.velocity, bed.yz) * 2.0f);
    const float vorticity = abs(swirl * particleVolume);
    float foam = self.foam * exp(-foamDecay * timeStep);
    foam += timeStep * (
        2.5f * saturate((froude - 0.9f) / 0.6f) +
        3.0f * climb * saturate(length(bed.yz) - 0.3f) +
        2.0f * saturate((vorticity - 1.2f) / 2.0f));

    FluidParticle result;
    result.position = position;
    result.velocity = velocity;
    result.depth = self.depth;
    result.bed = SampleBed(position).x;
    result.foam = saturate(foam);
    result.neighbors = self.neighbors;
    particlesA[index] = result;
}

// ---------------------------------------------------------------------------
// 이웃 찾기 : 칸 순서로 늘어세우기(Counting Sort)
// ---------------------------------------------------------------------------

[numthreads(ThreadCount, 1, 1)]
void CSClearCells(uint3 id : SV_DispatchThreadID)
{
    if (id.x < cellTotal)
    {
        cellCounts[id.x] = 0;
    }
}

// 입자가 든 칸의 수를 하나 늘리고, 늘리기 전의 수를 그 칸 안의 자기 순서로 받아 둡니다.
[numthreads(ThreadCount, 1, 1)]
void CSCount(uint3 id : SV_DispatchThreadID)
{
    const uint index = id.x;
    if (index >= particleCount)
    {
        return;
    }
    const int2 cell = CellOf(particlesA[index].position);
    const uint cellIndex = (uint)(cell.y * (int)gridColumns + cell.x);
    uint order;
    InterlockedAdd(cellCounts[cellIndex], 1u, order);
    particleCells[index] = uint2(cellIndex, order);
}

// 칸마다 앞선 칸들의 입자 수를 더해 시작 자리를 구합니다(Exclusive Prefix Sum).
// 한 Thread Group이 모든 칸을 맡습니다. Thread 하나가 이어진 칸 몇 개를 더한 뒤 Group 안에서 합을 이어 더합니다.
[numthreads(ScanThreadCount, 1, 1)]
void CSScan(uint3 local : SV_GroupThreadID)
{
    const uint thread = local.x;
    const uint perThread = (cellTotal + ScanThreadCount - 1) / ScanThreadCount;
    const uint first = thread * perThread;
    uint sum = 0;
    for (uint k = 0; k < perThread; ++k)
    {
        const uint cell = first + k;
        if (cell < cellTotal)
        {
            sum += cellCounts[cell];
        }
    }
    scanSums[thread] = sum;
    GroupMemoryBarrierWithGroupSync();

    // 한 번에 1, 2, 4, ...칸 앞의 합을 더하면 열 번 만에 앞선 모든 합이 모입니다(Hillis-Steele).
    for (uint offset = 1; offset < ScanThreadCount; offset <<= 1)
    {
        const uint add = thread >= offset ? scanSums[thread - offset] : 0;
        GroupMemoryBarrierWithGroupSync();
        scanSums[thread] += add;
        GroupMemoryBarrierWithGroupSync();
    }

    uint running = scanSums[thread] - sum;
    for (uint m = 0; m < perThread; ++m)
    {
        const uint cell = first + m;
        if (cell < cellTotal)
        {
            cellStarts[cell] = running;
            running += cellCounts[cell];
        }
    }
}

// 칸의 시작 자리 + 칸 안의 순서로 옮기면 같은 칸의 입자가 붙어 늘어섭니다.
[numthreads(ThreadCount, 1, 1)]
void CSScatter(uint3 id : SV_DispatchThreadID)
{
    const uint index = id.x;
    if (index >= particleCount)
    {
        return;
    }
    const uint2 cell = particleCells[index];
    particlesB[cellStarts[cell.x] + cell.y] = particlesA[index];
}

// ---------------------------------------------------------------------------
// 칸으로 찾기 : 주변 3x3칸의 입자만 봅니다.
// ---------------------------------------------------------------------------

[numthreads(ThreadCount, 1, 1)]
void CSDepth(uint3 id : SV_DispatchThreadID)
{
    const uint index = id.x;
    if (index >= particleCount)
    {
        return;
    }
    const float2 position = particlesB[index].position;
    const int2 cell = CellOf(position);
    float depth = 0.0f;
    float count = 0.0f;
    [loop]
    for (int row = -1; row <= 1; ++row)
    {
        [loop]
        for (int column = -1; column <= 1; ++column)
        {
            uint cellIndex;
            if (!FindCell(cell, int2(column, row), cellIndex))
            {
                continue;
            }
            const uint first = cellStarts[cellIndex];
            const uint last = first + cellCounts[cellIndex];
            for (uint other = first; other < last; ++other)
            {
                AddDepthWithMirrors(position, particlesB[other].position, depth, count);
            }
        }
    }
    particlesB[index].depth = depth * particleVolume;
    particlesB[index].neighbors = count;
}

[numthreads(ThreadCount, 1, 1)]
void CSForce(uint3 id : SV_DispatchThreadID)
{
    const uint index = id.x;
    if (index >= particleCount)
    {
        return;
    }
    const FluidParticle self = particlesB[index];
    const float depth = max(self.depth, MinDepth);
    const float waveSpeed = sqrt(gravity * depth);
    const int2 cell = CellOf(self.position);
    float2 pressure = 0.0f;
    float2 viscous = 0.0f;
    float swirl = 0.0f;
    [loop]
    for (int row = -1; row <= 1; ++row)
    {
        [loop]
        for (int column = -1; column <= 1; ++column)
        {
            uint cellIndex;
            if (!FindCell(cell, int2(column, row), cellIndex))
            {
                continue;
            }
            const uint first = cellStarts[cellIndex];
            const uint last = first + cellCounts[cellIndex];
            for (uint other = first; other < last; ++other)
            {
                const FluidParticle neighbor = particlesB[other];
                AddForceWithMirrors(
                    self.position, self.velocity, depth, waveSpeed,
                    neighbor.position, neighbor.velocity, neighbor.depth,
                    pressure, viscous, swirl);
            }
        }
    }
    Integrate(index, self, pressure, viscous, swirl);
}

// ---------------------------------------------------------------------------
// 모두와 견주기 : 칸 없이 모든 입자 쌍을 봅니다. 실험실에서 칸으로 찾기와 시간을 견줍니다.
// Group이 입자 256개씩을 Group Shared Memory에 올려 두고 함께 읽습니다.
// ---------------------------------------------------------------------------

[numthreads(ThreadCount, 1, 1)]
void CSDepthAllPairs(uint3 id : SV_DispatchThreadID, uint3 local : SV_GroupThreadID)
{
    const uint index = id.x;
    const float2 position = particlesB[min(index, particleCount - 1)].position;
    float depth = 0.0f;
    float count = 0.0f;
    for (uint first = 0; first < particleCount; first += ThreadCount)
    {
        sharedPositions[local.x] = particlesB[min(first + local.x, particleCount - 1)].position;
        GroupMemoryBarrierWithGroupSync();
        const uint tileCount = min(ThreadCount, particleCount - first);
        for (uint k = 0; k < tileCount; ++k)
        {
            AddDepthWithMirrors(position, sharedPositions[k], depth, count);
        }
        GroupMemoryBarrierWithGroupSync();
    }
    if (index < particleCount)
    {
        particlesB[index].depth = depth * particleVolume;
        particlesB[index].neighbors = count;
    }
}

[numthreads(ThreadCount, 1, 1)]
void CSForceAllPairs(uint3 id : SV_DispatchThreadID, uint3 local : SV_GroupThreadID)
{
    const uint index = id.x;
    const FluidParticle self = particlesB[min(index, particleCount - 1)];
    const float depth = max(self.depth, MinDepth);
    const float waveSpeed = sqrt(gravity * depth);
    float2 pressure = 0.0f;
    float2 viscous = 0.0f;
    float swirl = 0.0f;
    for (uint first = 0; first < particleCount; first += ThreadCount)
    {
        const FluidParticle loaded = particlesB[min(first + local.x, particleCount - 1)];
        sharedPositions[local.x] = loaded.position;
        sharedVelocities[local.x] = loaded.velocity;
        sharedDepths[local.x] = loaded.depth;
        GroupMemoryBarrierWithGroupSync();
        const uint tileCount = min(ThreadCount, particleCount - first);
        for (uint k = 0; k < tileCount; ++k)
        {
            AddForceWithMirrors(
                self.position, self.velocity, depth, waveSpeed,
                sharedPositions[k], sharedVelocities[k], sharedDepths[k],
                pressure, viscous, swirl);
        }
        GroupMemoryBarrierWithGroupSync();
    }
    if (index < particleCount)
    {
        Integrate(index, self, pressure, viscous, swirl);
    }
}

// ---------------------------------------------------------------------------
// 수면 : 격자의 점마다 주변 입자를 모아 깊이와 흐름, 거품을 구합니다. 초원의 물 Shader가 이 점을 잇습니다.
// ---------------------------------------------------------------------------

void AddSurface(float2 position, FluidParticle particle, float2 otherPosition, float2 otherVelocity,
    inout float weight, inout float2 flow, inout float foam)
{
    const float2 offset = Separation(position, otherPosition);
    const float squared = dot(offset, offset);
    if (squared < kernelRadius * kernelRadius)
    {
        const float w = KernelValue(sqrt(squared));
        weight += w;
        flow += w * otherVelocity;
        foam += w * particle.foam;
    }
}

[numthreads(8, 8, 1)]
void CSSurface(uint3 id : SV_DispatchThreadID)
{
    if (id.x >= surfaceColumns || id.y >= surfaceRows)
    {
        return;
    }
    const float2 position = domainMin + float2(id.xy) * surfaceSpacing;
    const int2 cell = CellOf(position);
    float weight = 0.0f;
    float2 flow = 0.0f;
    float foam = 0.0f;
    [loop]
    for (int row = -1; row <= 1; ++row)
    {
        [loop]
        for (int column = -1; column <= 1; ++column)
        {
            uint cellIndex;
            if (!FindCell(cell, int2(column, row), cellIndex))
            {
                continue;
            }
            const uint first = cellStarts[cellIndex];
            const uint last = first + cellCounts[cellIndex];
            for (uint other = first; other < last; ++other)
            {
                const FluidParticle particle = particlesB[other];
                AddSurface(position, particle, particle.position, particle.velocity, weight, flow, foam);
                if (HasFlag(WallsU))
                {
                    const float2 flipped = float2(-particle.velocity.x, particle.velocity.y);
                    AddSurface(position, particle,
                        float2(2.0f * domainMin.x - particle.position.x, particle.position.y), flipped, weight, flow, foam);
                    AddSurface(position, particle,
                        float2(2.0f * (domainMin.x + domainSize.x) - particle.position.x, particle.position.y), flipped, weight, flow, foam);
                }
            }
        }
    }

    const float3 bed = SampleBed(position);
    const float safeWeight = max(weight, 1e-6f);
    FluidSurfacePoint surfacePoint;
    surfacePoint.depth = weight * particleVolume;
    surfacePoint.velocity = flow / safeWeight;
    surfacePoint.foam = foam / safeWeight;
    surfacePoint.bed = bed.x;
    surfacePoint.elevation = bed.x + surfacePoint.depth;
    surfacePoint.padding = float2(0.0f, 0.0f);
    surfacePoints[id.y * surfaceColumns + id.x] = surfacePoint;
}
