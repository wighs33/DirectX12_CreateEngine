#pragma once

#include <d3dcompiler.h>
#include <wrl.h>

#include <cstddef>
#include <string>
#include <unordered_map>

// Shader.hlsl의 함수를 한 번씩만 컴파일해 두고 PSO를 만들 때 꺼내 줍니다.
class ShaderLibrary final
{
public:
    ShaderLibrary() = default;
    ~ShaderLibrary() = default;

    ShaderLibrary(const ShaderLibrary&) = delete;
    ShaderLibrary& operator=(const ShaderLibrary&) = delete;

    // 처음 찾는 함수는 그 자리에서 컴파일합니다. 실패하면 nullptr을 반환합니다.
    ID3DBlob* Get(const char* entryPoint, const char* target);

    // 컴파일한 것을 모두 버립니다. 다음 Get은 다시 컴파일합니다.
    void Clear();

    std::size_t GetCount() const;

private:
    std::unordered_map<std::string, Microsoft::WRL::ComPtr<ID3DBlob>> blobs_;
};
