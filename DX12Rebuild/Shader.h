#pragma once

//열거형을 통해 PSO 전환에 사용
enum class ERenderState
{
	Default = 0,
	Texture,
	Skybox,
	Unlit,
	//-----------------------------------
	//[아래 코드는 AI로 구현됨]
	UI,
	MaskedUI,
	//-----------------------------------
	NormalMap,
	Billboard,
	ParticleSO,
	ParticleRender,
	NumStates //상태 종류 카운트
};

struct CB_SceneInfo
{
	XMFLOAT4X4	view;
	XMFLOAT4X4	proj;
	XMFLOAT4X4	viewSky;
	XMFLOAT3	cameraPos;
	//임시로 이렇게 설정함. 실제 시간값 아님에 주의
	float fTime = 0.0f;
	float fElapsedTime = 0.0f;
};

//Root Signature와 Shader Bytecode 지정 필요
D3D12_GRAPHICS_PIPELINE_STATE_DESC CreateDefaultPipelineState(const D3D12_INPUT_ELEMENT_DESC* inputElemDesc, UINT numElements = 4);
HRESULT CompileShaderFromFile(ComPtr<ID3DBlob>& blob, const LPCWSTR fileName, const LPCSTR entryPoint, const LPCSTR version);

class CShader {
public:
	CShader();
	virtual ~CShader();

	HRESULT CreateRootSignature(const ComPtr<ID3D12Device>& cpDevice);
	HRESULT CreateShader(const ComPtr<ID3D12Device>& cpDevice);
	
	HRESULT AddPipelineState(
		const ComPtr<ID3D12Device>& cpDevice,
		const ERenderState& state,
		const D3D12_GRAPHICS_PIPELINE_STATE_DESC& pipelineState);

	void SetGraphicsRootSignature(
		const ComPtr<ID3D12GraphicsCommandList>& cpCommandList);
	void SetPipelineState(
		const ComPtr<ID3D12GraphicsCommandList>& cpCommandList,
		const ERenderState& state);

protected:
	ComPtr<ID3D12RootSignature>		m_cpRootSignature;
	//PSO
	std::unordered_map<ERenderState, ComPtr<ID3D12PipelineState>> m_cpPipelineState;

};