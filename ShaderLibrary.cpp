#include "ShaderLibrary.h"

#include "ShaderCompiler.h"

ID3DBlob* ShaderLibrary::Get(const char* entryPoint, const char* target)
{
    if (entryPoint == nullptr || target == nullptr)
    {
        return nullptr;
    }

    // 같은 함수라도 Vertex Shader와 Pixel Shader는 다른 코드이므로 둘을 함께 열쇠로 씁니다.
    const std::string key = std::string(entryPoint) + "|" + target;
    const auto found = blobs_.find(key);
    if (found != blobs_.end())
    {
        return found->second.Get();
    }

    Microsoft::WRL::ComPtr<ID3DBlob> blob;
    if (!ShaderCompiler::Compile(L"Shader.hlsl", entryPoint, target, blob))
    {
        return nullptr;
    }

    ID3DBlob* const result = blob.Get();
    blobs_.emplace(key, std::move(blob));
    return result;
}

void ShaderLibrary::Clear()
{
    blobs_.clear();
}

std::size_t ShaderLibrary::GetCount() const
{
    return blobs_.size();
}
