#include "pch.h"
#include "Shader.h"
#include "GameObject.h"


D3D12_GRAPHICS_PIPELINE_STATE_DESC CreateGraphicsPipelineState(const D3D12_INPUT_ELEMENT_DESC* inputElemDesc, UINT numElements)
{
	//PSO Creation
	D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc;
	::ZeroMemory(&psoDesc, sizeof(D3D12_GRAPHICS_PIPELINE_STATE_DESC));

	//BlendDesc
	psoDesc.BlendState.AlphaToCoverageEnable = FALSE;
	psoDesc.BlendState.IndependentBlendEnable = FALSE;
	psoDesc.BlendState.RenderTarget[0].BlendEnable = FALSE;
	psoDesc.BlendState.RenderTarget[0].LogicOpEnable = FALSE;
	psoDesc.BlendState.RenderTarget[0].SrcBlend = D3D12_BLEND_ONE;
	psoDesc.BlendState.RenderTarget[0].DestBlend = D3D12_BLEND_ZERO;
	psoDesc.BlendState.RenderTarget[0].BlendOp = D3D12_BLEND_OP_ADD;
	psoDesc.BlendState.RenderTarget[0].SrcBlendAlpha = D3D12_BLEND_ONE;
	psoDesc.BlendState.RenderTarget[0].DestBlendAlpha = D3D12_BLEND_ZERO;
	psoDesc.BlendState.RenderTarget[0].BlendOpAlpha = D3D12_BLEND_OP_ADD;
	psoDesc.BlendState.RenderTarget[0].LogicOp = D3D12_LOGIC_OP_NOOP;
	psoDesc.BlendState.RenderTarget[0].RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;

	psoDesc.SampleMask = 0xffffffff;

	//RS
	psoDesc.RasterizerState.FillMode = D3D12_FILL_MODE_SOLID;
	psoDesc.RasterizerState.CullMode = D3D12_CULL_MODE_BACK;
	psoDesc.RasterizerState.FrontCounterClockwise = FALSE;
	psoDesc.RasterizerState.DepthBias = 0;
	psoDesc.RasterizerState.DepthBiasClamp = 0.0f;
	psoDesc.RasterizerState.SlopeScaledDepthBias = 0.0f;
	psoDesc.RasterizerState.DepthClipEnable = TRUE;
	psoDesc.RasterizerState.MultisampleEnable = FALSE;
	psoDesc.RasterizerState.AntialiasedLineEnable = TRUE;
	psoDesc.RasterizerState.ForcedSampleCount = 0;
	psoDesc.RasterizerState.ConservativeRaster = D3D12_CONSERVATIVE_RASTERIZATION_MODE_OFF;

	//Depth Stencil
	psoDesc.DepthStencilState.DepthEnable = TRUE;
	psoDesc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ALL;
	psoDesc.DepthStencilState.DepthFunc = D3D12_COMPARISON_FUNC_LESS;
	psoDesc.DepthStencilState.StencilEnable = FALSE;
	psoDesc.DepthStencilState.StencilReadMask = 0x00;
	psoDesc.DepthStencilState.StencilWriteMask = 0x00;
	psoDesc.DepthStencilState.FrontFace.StencilFailOp = D3D12_STENCIL_OP_KEEP;
	psoDesc.DepthStencilState.FrontFace.StencilDepthFailOp = D3D12_STENCIL_OP_KEEP;
	psoDesc.DepthStencilState.FrontFace.StencilPassOp = D3D12_STENCIL_OP_KEEP;
	psoDesc.DepthStencilState.FrontFace.StencilFunc = D3D12_COMPARISON_FUNC_NEVER;
	psoDesc.DepthStencilState.BackFace.StencilFailOp = D3D12_STENCIL_OP_KEEP;
	psoDesc.DepthStencilState.BackFace.StencilDepthFailOp = D3D12_STENCIL_OP_KEEP;
	psoDesc.DepthStencilState.BackFace.StencilPassOp = D3D12_STENCIL_OP_KEEP;
	psoDesc.DepthStencilState.BackFace.StencilFunc = D3D12_COMPARISON_FUNC_NEVER;

	D3D12_INPUT_LAYOUT_DESC inputDesc;
	::ZeroMemory(&inputDesc, sizeof(D3D12_INPUT_LAYOUT_DESC));
	inputDesc.pInputElementDescs = inputElemDesc;
	inputDesc.NumElements = numElements;

	psoDesc.InputLayout = inputDesc;

	//Triangle Strip Cut
	psoDesc.IBStripCutValue = D3D12_INDEX_BUFFER_STRIP_CUT_VALUE_DISABLED;

	psoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;

	psoDesc.NumRenderTargets = 1;

	psoDesc.RTVFormats[0] = DXGI_FORMAT_R8G8B8A8_UNORM;

	psoDesc.DSVFormat = DXGI_FORMAT_D24_UNORM_S8_UINT;

	//Multisample
	psoDesc.SampleDesc.Count = 1;

	psoDesc.NodeMask = 0;

	psoDesc.Flags = D3D12_PIPELINE_STATE_FLAG_NONE;

	return psoDesc;
}

HRESULT CompileShaderFromFile(ComPtr<ID3DBlob>& blob, const LPCWSTR fileName, const LPCSTR entryPoint, const LPCSTR version)
{
	UINT nCompileFlags = 0;

#if defined _DEBUG
	nCompileFlags = D3DCOMPILE_DEBUG | D3DCOMPILE_SKIP_OPTIMIZATION;
#endif

	ComPtr<ID3DBlob> errBlob;
	HRESULT hr;
	hr = D3DCompileFromFile(fileName, NULL, D3D_COMPILE_STANDARD_FILE_INCLUDE, entryPoint, version, nCompileFlags, NULL, blob.ReleaseAndGetAddressOf(), errBlob.ReleaseAndGetAddressOf());
	if (FAILED(hr))
	{
		if (errBlob)
			OutputDebugStringA((char*)errBlob->GetBufferPointer());
		return hr;
	}

	return S_OK;
}


//----------------------------------
// 
// CGraphicsShader
// 
//----------------------------------
CGraphicsShader::CGraphicsShader()
{
}

CGraphicsShader::~CGraphicsShader()
{
}

HRESULT CGraphicsShader::CreateRootSignature(const ComPtr<ID3D12Device>& cpDevice)
{
	D3D12_ROOT_PARAMETER rootParams[9];

	//b0: World, WorldInv
	D3D12_DESCRIPTOR_RANGE ObjectDescRange;
	ObjectDescRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_CBV;
	ObjectDescRange.NumDescriptors = 1;
	ObjectDescRange.BaseShaderRegister = 0;
	ObjectDescRange.RegisterSpace = 0;
	ObjectDescRange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

	rootParams[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
	rootParams[0].DescriptorTable.NumDescriptorRanges = 1;
	rootParams[0].DescriptorTable.pDescriptorRanges = &ObjectDescRange;
	rootParams[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

	//b1: Material
	D3D12_DESCRIPTOR_RANGE MaterialDescRange;
	MaterialDescRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_CBV;
	MaterialDescRange.NumDescriptors = 1;
	MaterialDescRange.BaseShaderRegister = 1;
	MaterialDescRange.RegisterSpace = 0;
	MaterialDescRange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

	rootParams[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
	rootParams[1].DescriptorTable.NumDescriptorRanges = 1;
	rootParams[1].DescriptorTable.pDescriptorRanges = &MaterialDescRange;
	rootParams[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

	//b2: View, Proj, ViewSky
	D3D12_DESCRIPTOR_RANGE SceneDescRange;
	SceneDescRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_CBV;
	SceneDescRange.NumDescriptors = 1;
	SceneDescRange.BaseShaderRegister = 2;
	SceneDescRange.RegisterSpace = 0;
	SceneDescRange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

	rootParams[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
	rootParams[2].DescriptorTable.NumDescriptorRanges = 1;
	rootParams[2].DescriptorTable.pDescriptorRanges = &SceneDescRange;
	rootParams[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

	//b3: LightViewProjNear, Far
	D3D12_DESCRIPTOR_RANGE LightDescRange;
	LightDescRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_CBV;
	LightDescRange.NumDescriptors = 1;
	LightDescRange.BaseShaderRegister = 3;
	LightDescRange.RegisterSpace = 0;
	LightDescRange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

	rootParams[3].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
	rootParams[3].DescriptorTable.NumDescriptorRanges = 1;
	rootParams[3].DescriptorTable.pDescriptorRanges = &LightDescRange;
	rootParams[3].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

	//텍스쳐용. 단순화 필요
	D3D12_DESCRIPTOR_RANGE descRange;
	descRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
	descRange.NumDescriptors = 1;
	descRange.BaseShaderRegister = 0;
	descRange.RegisterSpace = 0;
	descRange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

	rootParams[4].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
	rootParams[4].DescriptorTable.NumDescriptorRanges = 1;
	rootParams[4].DescriptorTable.pDescriptorRanges = &descRange;
	rootParams[4].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

	//노멀맵용
	D3D12_DESCRIPTOR_RANGE descRange2;
	descRange2.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
	descRange2.NumDescriptors = 1;
	descRange2.BaseShaderRegister = 1;
	descRange2.RegisterSpace = 0;
	descRange2.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

	rootParams[5].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
	rootParams[5].DescriptorTable.NumDescriptorRanges = 1;
	rootParams[5].DescriptorTable.pDescriptorRanges = &descRange2;
	rootParams[5].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

	//마스크용
	D3D12_DESCRIPTOR_RANGE descRange3;
	descRange3.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
	descRange3.NumDescriptors = 1;
	descRange3.BaseShaderRegister = 2;
	descRange3.RegisterSpace = 0;
	descRange3.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

	rootParams[6].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
	rootParams[6].DescriptorTable.NumDescriptorRanges = 1;
	rootParams[6].DescriptorTable.pDescriptorRanges = &descRange3;
	rootParams[6].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

	//빌보드 부쉬용
	D3D12_DESCRIPTOR_RANGE descRange4;
	descRange4.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
	descRange4.NumDescriptors = 1;
	descRange4.BaseShaderRegister = 3;
	descRange4.RegisterSpace = 0;
	descRange4.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

	rootParams[7].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
	rootParams[7].DescriptorTable.NumDescriptorRanges = 1;
	rootParams[7].DescriptorTable.pDescriptorRanges = &descRange4;
	rootParams[7].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

	//쉐도우 맵용
	D3D12_DESCRIPTOR_RANGE descRange5;
	descRange5.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
	descRange5.NumDescriptors = 1;
	descRange5.BaseShaderRegister = 4;
	descRange5.RegisterSpace = 0;
	descRange5.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

	rootParams[8].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
	rootParams[8].DescriptorTable.NumDescriptorRanges = 1;
	rootParams[8].DescriptorTable.pDescriptorRanges = &descRange5;
	rootParams[8].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

	//Static Sampler
	D3D12_STATIC_SAMPLER_DESC samplerDesc[3];
	::ZeroMemory(samplerDesc, sizeof(D3D12_STATIC_SAMPLER_DESC) * 3);
	samplerDesc[0].Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
	samplerDesc[0].AddressU = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
	samplerDesc[0].AddressV = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
	samplerDesc[0].AddressW = D3D12_TEXTURE_ADDRESS_MODE_WRAP;
	samplerDesc[0].MipLODBias = 0;
	samplerDesc[0].MaxAnisotropy = 1;
	samplerDesc[0].ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
	samplerDesc[0].BorderColor = D3D12_STATIC_BORDER_COLOR_TRANSPARENT_BLACK;
	samplerDesc[0].MinLOD = 0;
	samplerDesc[0].MaxLOD = D3D12_FLOAT32_MAX;
	samplerDesc[0].ShaderRegister = 0;
	samplerDesc[0].RegisterSpace = 0;
	samplerDesc[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

	samplerDesc[1] = samplerDesc[0];
	samplerDesc[1].AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
	samplerDesc[1].AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
	samplerDesc[1].AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
	samplerDesc[1].ShaderRegister = 1;

	//쉐도우맵용 샘플러
	samplerDesc[2] = samplerDesc[0];
	samplerDesc[2].ShaderRegister = 2;
	samplerDesc[2].AddressU = D3D12_TEXTURE_ADDRESS_MODE_BORDER;
	samplerDesc[2].AddressV = D3D12_TEXTURE_ADDRESS_MODE_BORDER;
	samplerDesc[2].AddressW = D3D12_TEXTURE_ADDRESS_MODE_BORDER;
	samplerDesc[2].ComparisonFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
	samplerDesc[2].Filter = D3D12_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
	//범위 밖은 1.0 -> 그림자 안 나오게
	samplerDesc[2].BorderColor = D3D12_STATIC_BORDER_COLOR_OPAQUE_WHITE;

	D3D12_ROOT_SIGNATURE_DESC rootSigDesc;
	::ZeroMemory(&rootSigDesc, sizeof(D3D12_ROOT_SIGNATURE_DESC));
	rootSigDesc.NumParameters = 9;
	rootSigDesc.pParameters = rootParams;
	rootSigDesc.NumStaticSamplers = 3;
	rootSigDesc.pStaticSamplers = samplerDesc;
	rootSigDesc.Flags = D3D12_ROOT_SIGNATURE_FLAG_ALLOW_INPUT_ASSEMBLER_INPUT_LAYOUT |
						D3D12_ROOT_SIGNATURE_FLAG_ALLOW_STREAM_OUTPUT;

	ComPtr<ID3DBlob> cpd3dBlob, cpd3dErrBlob;
	HRESULT hr = D3D12SerializeRootSignature(
		&rootSigDesc,
		D3D_ROOT_SIGNATURE_VERSION_1_0,
		cpd3dBlob.GetAddressOf(),
		cpd3dErrBlob.GetAddressOf()
	);
	if (FAILED(hr))
	{
		if (cpd3dErrBlob)
			OutputDebugStringA((char*)cpd3dErrBlob->GetBufferPointer());
		return hr;
	}

	hr = cpDevice->CreateRootSignature(
		0,
		cpd3dBlob->GetBufferPointer(),
		cpd3dBlob->GetBufferSize(),
		IID_PPV_ARGS(m_cpRootSignature.GetAddressOf())
	);
	if (FAILED(hr)) { OutputDebugString(L"CreateRootSignature(): CreateRootSignature() Failed\n"); return hr; }

	return S_OK;
}

HRESULT CGraphicsShader::CreateGraphicsPSO(const ComPtr<ID3D12Device>& cpDevice)
{
	HRESULT hr = CreateRootSignature(cpDevice);
	if (FAILED(hr)) { OutputDebugString(L"CGraphicsShader::CreateGraphicsPSO() CreateRootSignature()\n"); return hr; }

	//Input Layout
	D3D12_INPUT_ELEMENT_DESC inputElemDesc[4] =
	{
		{ "POSITION",	0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
		{ "COLOR",		0, DXGI_FORMAT_R32G32B32A32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
		{ "TEXCOORD",	0, DXGI_FORMAT_R32G32_FLOAT, 0, 28, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
		{ "NORMAL",		0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 36, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 }
	};

	D3D12_GRAPHICS_PIPELINE_STATE_DESC psoDesc = CreateGraphicsPipelineState(inputElemDesc);
	psoDesc.pRootSignature = m_cpRootSignature.Get();

	ComPtr<ID3DBlob> cpVS;
	ComPtr<ID3DBlob> cpPS;

	hr = CompileShaderFromFile(cpVS, L"Shaders.hlsl", "VSMain", "vs_5_0");
	if (FAILED(hr)) { OutputDebugString(L"CGraphicsShader::CreateGraphicsPSO() Failed to compile VSMain\n"); return hr; }
	hr = CompileShaderFromFile(cpPS, L"Shaders.hlsl", "PSMain", "ps_5_0");
	if (FAILED(hr)) { OutputDebugString(L"CGraphicsShader::CreateGraphicsPSO() Failed to compile PSMain\n"); return hr; }

	//Shaders
	psoDesc.VS.BytecodeLength = cpVS->GetBufferSize();
	psoDesc.VS.pShaderBytecode = cpVS->GetBufferPointer();
	psoDesc.PS.BytecodeLength = cpPS->GetBufferSize();
	psoDesc.PS.pShaderBytecode = cpPS->GetBufferPointer();

	//Default PSO
	m_cpPipelineState[ERenderState::Default] = ComPtr<ID3D12PipelineState>{};
	hr = cpDevice->CreateGraphicsPipelineState(
		&psoDesc,
		IID_PPV_ARGS(m_cpPipelineState[ERenderState::Default].ReleaseAndGetAddressOf())
	);
	if (FAILED(hr)) { OutputDebugString(L"PSO Creation Failed\n"); return hr; }

	//Texture PSO
	hr = CompileShaderFromFile(cpPS, L"Shaders.hlsl", "PSTex", "ps_5_0");
	if (FAILED(hr)) { OutputDebugString(L"CGraphicsShader::CreateGraphicsPSO() Failed to compile PSTex\n"); return hr; }
	m_cpPipelineState[ERenderState::Texture] = ComPtr<ID3D12PipelineState>{};
	psoDesc.PS.BytecodeLength = cpPS->GetBufferSize();
	psoDesc.PS.pShaderBytecode = cpPS->GetBufferPointer();
	hr = cpDevice->CreateGraphicsPipelineState(
		&psoDesc,
		IID_PPV_ARGS(m_cpPipelineState[ERenderState::Texture].ReleaseAndGetAddressOf())
	);
	if (FAILED(hr)) { OutputDebugString(L"Tex PSO Creation Failed\n"); return hr; }

	//Unlit PSO
	hr = CompileShaderFromFile(cpPS, L"Shaders.hlsl", "PSUnlit", "ps_5_0");
	if (FAILED(hr)) { OutputDebugString(L"CGraphicsShader::CreateGraphicsPSO() Failed to compile PSUnlit\n"); return hr; }
	m_cpPipelineState[ERenderState::Unlit] = ComPtr<ID3D12PipelineState>{};
	psoDesc.PS.BytecodeLength = cpPS->GetBufferSize();
	psoDesc.PS.pShaderBytecode = cpPS->GetBufferPointer();
	hr = cpDevice->CreateGraphicsPipelineState(
		&psoDesc,
		IID_PPV_ARGS(m_cpPipelineState[ERenderState::Unlit].ReleaseAndGetAddressOf())
	);
	if (FAILED(hr)) { OutputDebugString(L"Unlit PSO Creation Failed\n"); return hr; }

	//NormalMap PSO
	hr = CompileShaderFromFile(cpPS, L"Shaders.hlsl", "PSNormalMap", "ps_5_0");
	if (FAILED(hr)) { OutputDebugString(L"CGraphicsShader::CreateGraphicsPSO() Failed to compile PSNormalMap\n"); return hr; }
	m_cpPipelineState[ERenderState::NormalMap] = ComPtr<ID3D12PipelineState>{};
	psoDesc.PS.BytecodeLength = cpPS->GetBufferSize();
	psoDesc.PS.pShaderBytecode = cpPS->GetBufferPointer();
	hr = cpDevice->CreateGraphicsPipelineState(
		&psoDesc,
		IID_PPV_ARGS(m_cpPipelineState[ERenderState::NormalMap].ReleaseAndGetAddressOf())
	);
	if (FAILED(hr)) { OutputDebugString(L"NormalMap PSO Creation Failed\n"); return hr; }

	//Skybox PSO
	hr = CompileShaderFromFile(cpVS, L"Shaders.hlsl", "VSSky", "vs_5_0");
	if (FAILED(hr)) { OutputDebugString(L"CGraphicsShader::CreateGraphicsPSO() Failed to compile VSSky\n"); return hr; }
	hr = CompileShaderFromFile(cpPS, L"Shaders.hlsl", "PSSky", "ps_5_0");
	if (FAILED(hr)) { OutputDebugString(L"CGraphicsShader::CreateGraphicsPSO() Failed to compile PSSky\n"); return hr; }

	m_cpPipelineState[ERenderState::Skybox] = ComPtr<ID3D12PipelineState>{};
	psoDesc.VS.BytecodeLength = cpVS->GetBufferSize();
	psoDesc.VS.pShaderBytecode = cpVS->GetBufferPointer();
	psoDesc.PS.BytecodeLength = cpPS->GetBufferSize();
	psoDesc.PS.pShaderBytecode = cpPS->GetBufferPointer();
	psoDesc.DepthStencilState.DepthEnable = FALSE;
	psoDesc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
	hr = cpDevice->CreateGraphicsPipelineState(
		&psoDesc,
		IID_PPV_ARGS(m_cpPipelineState[ERenderState::Skybox].ReleaseAndGetAddressOf())
	);
	if (FAILED(hr)) { OutputDebugString(L"Sky PSO Creation Failed\n"); return hr; }

	//UI PSO
	//-----------------------------------
	//[아래 코드는 AI로 구현됨]
	hr = CompileShaderFromFile(cpVS, L"Shaders.hlsl", "VSMain", "vs_5_0");
	if (FAILED(hr)) { OutputDebugString(L"CGraphicsShader::CreateGraphicsPSO() Failed to compile VSMain\n"); return hr; }
	psoDesc.VS.BytecodeLength = cpVS->GetBufferSize();
	psoDesc.VS.pShaderBytecode = cpVS->GetBufferPointer();
	psoDesc.DepthStencilState.DepthEnable = FALSE;
	psoDesc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
	D3D12_RENDER_TARGET_BLEND_DESC& uiBlend = psoDesc.BlendState.RenderTarget[0];
	uiBlend.BlendEnable = TRUE;
	uiBlend.SrcBlend = D3D12_BLEND_SRC_ALPHA;
	uiBlend.DestBlend = D3D12_BLEND_INV_SRC_ALPHA;
	uiBlend.BlendOp = D3D12_BLEND_OP_ADD;
	uiBlend.SrcBlendAlpha = D3D12_BLEND_ONE;
	uiBlend.DestBlendAlpha = D3D12_BLEND_INV_SRC_ALPHA;
	uiBlend.BlendOpAlpha = D3D12_BLEND_OP_ADD;
	//-----------------------------------
	hr = CompileShaderFromFile(cpPS, L"Shaders.hlsl", "PSUI", "ps_5_0");
	if (FAILED(hr)) { OutputDebugString(L"CGraphicsShader::CreateGraphicsPSO() Failed to compile PSUI\n"); return hr; }
	psoDesc.PS.BytecodeLength = cpPS->GetBufferSize();
	psoDesc.PS.pShaderBytecode = cpPS->GetBufferPointer();
	hr = cpDevice->CreateGraphicsPipelineState(&psoDesc,
		IID_PPV_ARGS(m_cpPipelineState[ERenderState::UI].ReleaseAndGetAddressOf()));
	if (FAILED(hr)) { OutputDebugString(L"UI PSO Creation Failed\n"); return hr; }

	//MaskedUI PSO
	hr = CompileShaderFromFile(cpPS, L"Shaders.hlsl", "PSMaskedUI", "ps_5_0");
	if (FAILED(hr)) { OutputDebugString(L"CGraphicsShader::CreateGraphicsPSO() Failed to compile PSMaskedUI\n"); return hr; }
	psoDesc.PS.BytecodeLength = cpPS->GetBufferSize();
	psoDesc.PS.pShaderBytecode = cpPS->GetBufferPointer();
	hr = cpDevice->CreateGraphicsPipelineState(&psoDesc,
		IID_PPV_ARGS(m_cpPipelineState[ERenderState::MaskedUI].ReleaseAndGetAddressOf()));
	if (FAILED(hr)) { OutputDebugString(L"MaskedUI PSO Creation Failed\n"); return hr; }

	//Billboard PSO
	D3D12_INPUT_ELEMENT_DESC inputElemDescBillboard[2];
	inputElemDescBillboard[0] = { "POSITION", 0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1 };
	inputElemDescBillboard[1] = { "SIZE", 0, DXGI_FORMAT_R32G32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA, 1 };

	ComPtr<ID3DBlob> cpGS;

	hr = CompileShaderFromFile(cpVS, L"Shaders.hlsl", "VSBillboard", "vs_5_0");
	if (FAILED(hr)) { OutputDebugString(L"CGraphicsShader::CreateGraphicsPSO() Failed to compile VSBillboard\n"); return hr; }
	hr = CompileShaderFromFile(cpGS, L"Shaders.hlsl", "GSBillboardYaw", "gs_5_0");
	if (FAILED(hr)) { OutputDebugString(L"CGraphicsShader::CreateGraphicsPSO() Failed to compile GSBillboardYaw\n"); return hr; }
	hr = CompileShaderFromFile(cpPS, L"Shaders.hlsl", "PSBillboard", "ps_5_0");
	if (FAILED(hr)) { OutputDebugString(L"CGraphicsShader::CreateGraphicsPSO() Failed to compile PSBillboard\n"); return hr; }

	auto billboardPsoDesc = CreateGraphicsPipelineState(inputElemDescBillboard, 2);
	billboardPsoDesc.pRootSignature = m_cpRootSignature.Get();
	billboardPsoDesc.VS.BytecodeLength = cpVS->GetBufferSize();
	billboardPsoDesc.VS.pShaderBytecode = cpVS->GetBufferPointer();
	billboardPsoDesc.GS.BytecodeLength = cpGS->GetBufferSize();
	billboardPsoDesc.GS.pShaderBytecode = cpGS->GetBufferPointer();
	billboardPsoDesc.PS.BytecodeLength = cpPS->GetBufferSize();
	billboardPsoDesc.PS.pShaderBytecode = cpPS->GetBufferPointer();
	billboardPsoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT;
	billboardPsoDesc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
	hr = cpDevice->CreateGraphicsPipelineState(&billboardPsoDesc,
		IID_PPV_ARGS(m_cpPipelineState[ERenderState::Billboard].ReleaseAndGetAddressOf()));
	if (FAILED(hr)) { OutputDebugString(L"Billboard PSO Creation Failed\n"); return hr; }
	
	//ParticleSO PSO
	D3D12_INPUT_ELEMENT_DESC inputElemDescParticle[6] = {
		{ "POSITION",	0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 0, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
		{ "VELOCITY",	0, DXGI_FORMAT_R32G32B32_FLOAT, 0, 12, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
		{ "SIZE",		0, DXGI_FORMAT_R32G32_FLOAT, 0, 24, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
		{ "AGE",		0, DXGI_FORMAT_R32_FLOAT, 0, 32, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
		{ "LIFETIME",	0, DXGI_FORMAT_R32_FLOAT, 0, 36, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 },
		{ "ISPARTICLE", 0, DXGI_FORMAT_R32_UINT, 0, 40, D3D12_INPUT_CLASSIFICATION_PER_VERTEX_DATA, 0 }
	};
	auto particleSOPsoDesc = CreateGraphicsPipelineState(inputElemDescParticle, 6);
	particleSOPsoDesc.pRootSignature = m_cpRootSignature.Get();

	hr = CompileShaderFromFile(cpVS, L"Shaders.hlsl", "VSParticle", "vs_5_0");
	if (FAILED(hr)) { OutputDebugString(L"CGraphicsShader::CreateGraphicsPSO() Failed to compile VSParticle\n"); return hr; }
	hr = CompileShaderFromFile(cpGS, L"Shaders.hlsl", "GSParticleSO", "gs_5_0");
	if (FAILED(hr)) { OutputDebugString(L"CGraphicsShader::CreateGraphicsPSO() Failed to compile GSParticleSO\n"); return hr; }
	
	D3D12_SO_DECLARATION_ENTRY SODeclEntry[6] =
	{
		{ 0, "POSITION",	0, 0, 3, 0 },
		{ 0, "VELOCITY",	0, 0, 3, 0 },
		{ 0, "SIZE",		0, 0, 2, 0 },
		{ 0, "AGE",			0, 0, 1, 0 },
		{ 0, "LIFETIME",	0, 0, 1, 0 },
		{ 0, "ISPARTICLE",	0, 0, 1, 0 }
	};
	UINT bufferStrides[1] = { sizeof(ParticleVertex) };

	D3D12_STREAM_OUTPUT_DESC SODesc;
	SODesc.pSODeclaration = SODeclEntry;
	SODesc.NumEntries = 6;
	SODesc.pBufferStrides = bufferStrides;
	SODesc.NumStrides = 1;
	SODesc.RasterizedStream = D3D12_SO_NO_RASTERIZED_STREAM;

	particleSOPsoDesc.VS.BytecodeLength = cpVS->GetBufferSize();
	particleSOPsoDesc.VS.pShaderBytecode = cpVS->GetBufferPointer();
	particleSOPsoDesc.GS.BytecodeLength = cpGS->GetBufferSize();
	particleSOPsoDesc.GS.pShaderBytecode = cpGS->GetBufferPointer();
	particleSOPsoDesc.PS = { nullptr, 0 };
	particleSOPsoDesc.NumRenderTargets = 0;
	particleSOPsoDesc.RTVFormats[0] = DXGI_FORMAT_UNKNOWN;
	particleSOPsoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT;
	particleSOPsoDesc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
	particleSOPsoDesc.DepthStencilState.DepthEnable = FALSE;
	particleSOPsoDesc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
	particleSOPsoDesc.DSVFormat = DXGI_FORMAT_UNKNOWN;
	particleSOPsoDesc.StreamOutput = SODesc;
	hr = cpDevice->CreateGraphicsPipelineState(&particleSOPsoDesc,
		IID_PPV_ARGS(m_cpPipelineState[ERenderState::ParticleSO].ReleaseAndGetAddressOf()));
	if (FAILED(hr)) { OutputDebugString(L"ParticleSO PSO Creation Failed\n"); return hr; }

	//ParticleRender PSO
	auto particleRenderPsoDesc = CreateGraphicsPipelineState(inputElemDescParticle, 6);
	particleRenderPsoDesc.pRootSignature = m_cpRootSignature.Get();
	hr = CompileShaderFromFile(cpGS, L"Shaders.hlsl", "GSParticle", "gs_5_0");
	if (FAILED(hr)) { OutputDebugString(L"CGraphicsShader::CreateGraphicsPSO() Failed to compile GSParticle\n"); return hr; }
	hr = CompileShaderFromFile(cpPS, L"Shaders.hlsl", "PSParticle", "ps_5_0");
	if (FAILED(hr)) { OutputDebugString(L"CGraphicsShader::CreateGraphicsPSO() Failed to compile PSParticle\n"); return hr; }

	particleRenderPsoDesc.VS.BytecodeLength = cpVS->GetBufferSize();
	particleRenderPsoDesc.VS.pShaderBytecode = cpVS->GetBufferPointer();
	particleRenderPsoDesc.GS.BytecodeLength = cpGS->GetBufferSize();
	particleRenderPsoDesc.GS.pShaderBytecode = cpGS->GetBufferPointer();
	particleRenderPsoDesc.PS.BytecodeLength = cpPS->GetBufferSize();
	particleRenderPsoDesc.PS.pShaderBytecode = cpPS->GetBufferPointer();
	particleRenderPsoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT;
	particleRenderPsoDesc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
	particleRenderPsoDesc.DepthStencilState.DepthEnable = TRUE;
	particleRenderPsoDesc.DepthStencilState.DepthWriteMask = D3D12_DEPTH_WRITE_MASK_ZERO;
	auto& particleBlend = particleRenderPsoDesc.BlendState.RenderTarget[0];
	particleBlend.BlendEnable = TRUE;
	particleBlend.SrcBlend = D3D12_BLEND_SRC_ALPHA;
	particleBlend.DestBlend = D3D12_BLEND_ONE;
	hr = cpDevice->CreateGraphicsPipelineState(&particleRenderPsoDesc,
		IID_PPV_ARGS(m_cpPipelineState[ERenderState::ParticleRender].ReleaseAndGetAddressOf()));
	if (FAILED(hr)) { OutputDebugString(L"ParticleRender PSO Creation Failed\n"); return hr; }

	//Shadow PSO
	std::copy(std::begin(inputElemDesc), std::end(inputElemDesc), m_shadowInputElem);
	auto& shadowPsoDesc = m_shadowPSO;
	shadowPsoDesc = CreateGraphicsPipelineState(m_shadowInputElem);
	shadowPsoDesc.pRootSignature = m_cpRootSignature.Get();

	hr = CompileShaderFromFile(m_cpShadowVS, L"Shaders.hlsl", "VSShadow", "vs_5_0");
	if (FAILED(hr)) { OutputDebugString(L"CGraphicsShader::CreateGraphicsPSO() Failed to compile VSShadow\n"); return hr; }
	
	shadowPsoDesc.VS.pShaderBytecode = m_cpShadowVS->GetBufferPointer();
	shadowPsoDesc.VS.BytecodeLength = m_cpShadowVS->GetBufferSize();
	shadowPsoDesc.PS = { nullptr, 0 };
	shadowPsoDesc.NumRenderTargets = 0;
	shadowPsoDesc.RTVFormats[0] = DXGI_FORMAT_UNKNOWN;
	shadowPsoDesc.RasterizerState.DepthBias = config::stage::ShadowMapBias;
	shadowPsoDesc.RasterizerState.DepthBiasClamp = 0.05f;
	shadowPsoDesc.RasterizerState.SlopeScaledDepthBias = config::stage::ShadowMapSlopedScaledDepthBias;
	//shadowPsoDesc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
	hr = cpDevice->CreateGraphicsPipelineState(&shadowPsoDesc,
		IID_PPV_ARGS(m_cpPipelineState[ERenderState::Shadow].ReleaseAndGetAddressOf()));
	if (FAILED(hr)) { OutputDebugString(L"Shadow PSO Creation Failed\n"); return hr; }

	//BillboardShadow PSO

	hr = CompileShaderFromFile(cpVS, L"Shaders.hlsl", "VSBillboard", "vs_5_0");
	if (FAILED(hr)) { OutputDebugString(L"CGraphicsShader::CreateGraphicsPSO() Failed to compile VSBillboard\n"); return hr; }
	hr = CompileShaderFromFile(cpGS, L"Shaders.hlsl", "GSBillboardYaw", "gs_5_0");
	if (FAILED(hr)) { OutputDebugString(L"CGraphicsShader::CreateGraphicsPSO() Failed to compile GSBillboardYaw\n"); return hr; }
	hr = CompileShaderFromFile(cpPS, L"Shaders.hlsl", "PSBillboardShadow", "ps_5_0");
	if (FAILED(hr)) { OutputDebugString(L"CGraphicsShader::CreateGraphicsPSO() Failed to compile PSBillboardShadow\n"); return hr; }

	auto billboardShadowPsoDesc = CreateGraphicsPipelineState(inputElemDescBillboard, 2);
	billboardShadowPsoDesc.pRootSignature = m_cpRootSignature.Get();
	billboardShadowPsoDesc.VS.BytecodeLength = cpVS->GetBufferSize();
	billboardShadowPsoDesc.VS.pShaderBytecode = cpVS->GetBufferPointer();
	billboardShadowPsoDesc.GS.BytecodeLength = cpGS->GetBufferSize();
	billboardShadowPsoDesc.GS.pShaderBytecode = cpGS->GetBufferPointer();
	billboardShadowPsoDesc.PS.BytecodeLength = cpPS->GetBufferSize();
	billboardShadowPsoDesc.PS.pShaderBytecode = cpPS->GetBufferPointer();
	billboardShadowPsoDesc.NumRenderTargets = 0;
	billboardShadowPsoDesc.RTVFormats[0] = DXGI_FORMAT_UNKNOWN;
	billboardShadowPsoDesc.RasterizerState.DepthBias = config::stage::ShadowMapBias;
	billboardShadowPsoDesc.RasterizerState.DepthBiasClamp = 0.05f;
	billboardShadowPsoDesc.RasterizerState.SlopeScaledDepthBias = config::stage::ShadowMapSlopedScaledDepthBias;
	//billboardShadowPsoDesc.RasterizerState.CullMode = D3D12_CULL_MODE_NONE;
	billboardShadowPsoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT;
	hr = cpDevice->CreateGraphicsPipelineState(&billboardShadowPsoDesc,
		IID_PPV_ARGS(m_cpPipelineState[ERenderState::BillboardShadow].ReleaseAndGetAddressOf()));
	if (FAILED(hr)) { OutputDebugString(L"BillboardShadow PSO Creation Failed\n"); return hr; }

	return S_OK;
}

HRESULT CGraphicsShader::AddPipelineState(const ComPtr<ID3D12Device>& cpDevice, const ERenderState& state, const D3D12_GRAPHICS_PIPELINE_STATE_DESC& pipelineState)
{
	if (m_cpPipelineState.at(state)) {
		ComPtr<ID3D12PipelineState> backup = m_cpPipelineState[state];
		m_cpPipelineState[state] = ComPtr<ID3D12PipelineState>{};
		HRESULT hr = cpDevice->CreateGraphicsPipelineState(
			&pipelineState,
			IID_PPV_ARGS(m_cpPipelineState[state].ReleaseAndGetAddressOf())
		);
		if (FAILED(hr)) {
			OutputDebugString(L"Add PSO Failed\n");
			m_cpPipelineState[state] = backup;
			return hr;
		}
	}

	return S_OK;
}

void CGraphicsShader::SetShadowPSOBias(INT bias, float slopeScaledDepthBias)
{
	m_shadowPSO.RasterizerState.DepthBias = bias;
	m_shadowPSO.RasterizerState.SlopeScaledDepthBias = slopeScaledDepthBias;
}

void CGraphicsShader::SetGraphicsRootSignature(const ComPtr<ID3D12GraphicsCommandList>& cpCommandList)
{
	cpCommandList->SetGraphicsRootSignature(m_cpRootSignature.Get());
}

void CGraphicsShader::SetGraphicsPipeline(const ComPtr<ID3D12GraphicsCommandList>& cpCommandList, const ERenderState& state)
{
	try
	{
		ComPtr<ID3D12PipelineState>& PSO = m_cpPipelineState.at(state);
		cpCommandList->SetPipelineState(PSO.Get());
	}
	catch (...)
	{
		//해당 상태 PSO 존재하지 않음
		return;
	}
}


//------------------------------------------
// 
// CComputeShader
// 
//------------------------------------------
CComputeShader::CComputeShader()
{}

CComputeShader::~CComputeShader()
{}

HRESULT CComputeShader::CreateRootSignature(const ComPtr<ID3D12Device>&cpDevice)
{
	D3D12_DESCRIPTOR_RANGE srvDescRange{};
	srvDescRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
	srvDescRange.BaseShaderRegister = 0;
	srvDescRange.RegisterSpace = 0;
	srvDescRange.NumDescriptors = 1;
	srvDescRange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

	D3D12_ROOT_PARAMETER rootParams[3]{};
	rootParams[0].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
	rootParams[0].DescriptorTable.NumDescriptorRanges = 1;
	rootParams[0].DescriptorTable.pDescriptorRanges = &srvDescRange;
	rootParams[0].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

	D3D12_DESCRIPTOR_RANGE uavDescRange{};
	uavDescRange.RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_UAV;
	uavDescRange.BaseShaderRegister = 0;
	uavDescRange.RegisterSpace = 0;
	uavDescRange.NumDescriptors = 1;
	uavDescRange.OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;

	rootParams[1].ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
	rootParams[1].DescriptorTable.NumDescriptorRanges = 1;
	rootParams[1].DescriptorTable.pDescriptorRanges = &uavDescRange;
	rootParams[1].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

	//FXAA 토글용
	rootParams[2].ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
	rootParams[2].Constants.Num32BitValues = 1;
	rootParams[2].Constants.ShaderRegister = 0;
	rootParams[2].Constants.RegisterSpace = 0;
	rootParams[2].ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

	D3D12_STATIC_SAMPLER_DESC samplerDesc{};
	samplerDesc.AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
	samplerDesc.AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
	samplerDesc.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
	samplerDesc.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
	samplerDesc.ShaderRegister = 0;
	samplerDesc.RegisterSpace = 0;
	samplerDesc.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
	samplerDesc.MipLODBias = 0;
	samplerDesc.MaxAnisotropy = 1;
	samplerDesc.ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
	samplerDesc.BorderColor = D3D12_STATIC_BORDER_COLOR_TRANSPARENT_BLACK;
	samplerDesc.MinLOD = 0;
	samplerDesc.MaxLOD = D3D12_FLOAT32_MAX;

	D3D12_ROOT_SIGNATURE_DESC rootSigDesc{};
	rootSigDesc.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;
	rootSigDesc.NumParameters = 3;
	rootSigDesc.pParameters = rootParams;
	rootSigDesc.NumStaticSamplers = 1;
	rootSigDesc.pStaticSamplers = &samplerDesc;

	ComPtr<ID3DBlob> cpBlob, cpErrBlob;
	HRESULT hr = D3D12SerializeRootSignature(
		&rootSigDesc,
		D3D_ROOT_SIGNATURE_VERSION_1_0,
		cpBlob.ReleaseAndGetAddressOf(),
		cpErrBlob.ReleaseAndGetAddressOf());
	if (FAILED(hr))
	{
		if (cpErrBlob)
			OutputDebugStringA((char*)cpErrBlob->GetBufferPointer());
		return hr;
	}

	hr = cpDevice->CreateRootSignature(
		0,
		cpBlob->GetBufferPointer(),
		cpBlob->GetBufferSize(),
		IID_PPV_ARGS(m_cpRootSignature.ReleaseAndGetAddressOf()));
	if (FAILED(hr)) { OutputDebugString(L"CComputeShader::CreateRootSignature() CreateRootSignature\n"); return hr; }

	return S_OK;
}

HRESULT CComputeShader::CreateComputePSO(const ComPtr<ID3D12Device>& cpDevice)
{
	D3D12_COMPUTE_PIPELINE_STATE_DESC psoDesc{};

	ComPtr<ID3DBlob> cpCS;
	HRESULT hr = CompileShaderFromFile(cpCS, L"PostProcess.hlsl", "CSFXAA", "cs_5_1");
	if (FAILED(hr)) { OutputDebugString(L"CComputeShader::CreateComputePSO() Compile CS Failed\n"); return hr; }

	psoDesc.pRootSignature = m_cpRootSignature.Get();
	psoDesc.CS.pShaderBytecode = cpCS->GetBufferPointer();
	psoDesc.CS.BytecodeLength = cpCS->GetBufferSize();

	hr = cpDevice->CreateComputePipelineState(
		&psoDesc,
		IID_PPV_ARGS(m_cpPipelineState.ReleaseAndGetAddressOf()));
	if (FAILED(hr)) { OutputDebugString(L"CComputeShader::CreateComputePSO() CreateComputePSO Failed\n"); return hr; }

	return S_OK;
}

void CComputeShader::SetComputePipeline(const ComPtr<ID3D12GraphicsCommandList>& cpCommandList)
{
	cpCommandList->SetComputeRootSignature(m_cpRootSignature.Get());
	cpCommandList->SetPipelineState(m_cpPipelineState.Get());
}

