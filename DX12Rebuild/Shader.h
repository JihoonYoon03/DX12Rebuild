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
	Shadow,
	BillboardShadow,
	NumStates //상태 종류 카운트
};

struct CB_SceneInfo
{
	XMFLOAT4X4	view;
	XMFLOAT4X4	proj;
	XMFLOAT4X4	viewSky;
	XMFLOAT3	cameraPos;
	float fElapsedTime = 0.0f;
};

struct CB_ShadowInfo
{
	XMFLOAT4X4	lightViewProjNear;
	XMFLOAT4X4	lightViewProjFar;
	XMFLOAT3	sunlightDir;
	UINT		shadowMapSize;
	UINT		cascadeIndex;
};

//Root Signature와 Shader Bytecode 지정 필요
D3D12_GRAPHICS_PIPELINE_STATE_DESC CreateGraphicsPipelineState(const D3D12_INPUT_ELEMENT_DESC* inputElemDesc, UINT numElements = 4);
HRESULT CompileShaderFromFile(ComPtr<ID3DBlob>& blob, const LPCWSTR fileName, const LPCSTR entryPoint, const LPCSTR version);

class CGraphicsShader {
public:
	CGraphicsShader();
	virtual ~CGraphicsShader();

	HRESULT CreateRootSignature(const ComPtr<ID3D12Device>& cpDevice);
	HRESULT CreateGraphicsPSO(const ComPtr<ID3D12Device>& cpDevice);
	
	HRESULT AddPipelineState(
		const ComPtr<ID3D12Device>& cpDevice,
		const ERenderState& state,
		const D3D12_GRAPHICS_PIPELINE_STATE_DESC& pipelineState);

	void SetShadowPSOBias(INT bias, float slopeScaledDepthBias);

	void SetGraphicsRootSignature(
		const ComPtr<ID3D12GraphicsCommandList>& cpCommandList);
	void SetGraphicsPipeline(
		const ComPtr<ID3D12GraphicsCommandList>& cpCommandList,
		const ERenderState& state);

	D3D12_GRAPHICS_PIPELINE_STATE_DESC m_shadowPSO;
protected:
	ComPtr<ID3D12RootSignature>		m_cpRootSignature;
	//PSO
	std::unordered_map<ERenderState, ComPtr<ID3D12PipelineState>> m_cpPipelineState;

	ComPtr<ID3DBlob> m_cpShadowVS;
	D3D12_INPUT_ELEMENT_DESC m_shadowInputElem[4]{};
};

class CComputeShader {
public:
	CComputeShader();
	~CComputeShader();

	HRESULT CreateRootSignature(const ComPtr<ID3D12Device>& cpDevice);
	HRESULT CreateComputePSO(const ComPtr<ID3D12Device>& cpDevice);

	void SetComputePipeline(const ComPtr<ID3D12GraphicsCommandList>& cpCommandList);

protected:
	ComPtr<ID3D12RootSignature>		m_cpRootSignature;
	ComPtr<ID3D12PipelineState>		m_cpPipelineState;
};