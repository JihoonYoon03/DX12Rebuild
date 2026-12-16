#include "pch.h"
#include "GameFramework.h"
#include "Mesh.h"
#include "Shader.h"
#include "Texture.h"
#include "Scene.h"
#include "GameObject.h"
//-----------------------------------
//[아래 코드는 AI로 구현됨]
#include <windowsx.h>
//-----------------------------------

std::random_device rd;
std::mt19937 dre{ rd() };

CGameFramework::CGameFramework()
{
	m_nRTVDescIncrementSize = 0;

	m_hdFenceEvent = NULL;
	//for (int i = 0; i < m_nSwapChainBuffers; ++i) m_nFenceValues[i] = 0;
	m_nFenceValues = 0;

	m_nClientW = config::FRAME_BUFFER_W;
	m_nClientH = config::FRAME_BUFFER_H;

	m_ptOldCursorPos = { 0, 0 };

	m_upDescHeapAllocator = std::make_unique<CDescHeapAllocator>();

	// 탱크 전투 씬 생성
	m_spTankScene = std::make_shared<CTankGameScene>();
	//-----------------------------------
	//[아래 코드는 AI로 구현됨]
	// 헬리콥터 연습과 전투에 사용할 씬 생성
	m_spHelicopterScene = std::make_shared<CHelicopterGameScene>();
	//-----------------------------------

	m_wsTitle = L"DX12 Base Framework (";
}

CGameFramework::~CGameFramework()
{
}

bool CGameFramework::OnCreate(HINSTANCE hInstance, HWND hWnd)
{
	m_hInstance = hInstance;
	m_hWnd = hWnd;

	if (FAILED(CreateDevice()))				return false;
	if (FAILED(CreateCommandQueueList()))	return false;
	if (FAILED(CreateRTVDSVDescHeaps()))	return false;
	if (FAILED(CreateSwapChain()))			return false;
	//CreateRTV();
	if (FAILED(CreateDSV()))				return false;

	if (FAILED(m_upDescHeapAllocator->CreateDescHeap(m_cpDevice)))		return false;
	//디스크립터 힙 공간 할당받기
	if (FAILED(m_upDescHeapAllocator->AllocateHeapSlot(m_sceneSRV)))		return false;
	if (FAILED(m_upDescHeapAllocator->AllocateHeapSlot(m_postProcessUAV)))	return false;

	if (FAILED(CreatePostProcessTextures()))	return false;

	if (FAILED(BuildObjects()))					return false;
	m_timer.Reset();

	return true;
}

void CGameFramework::OnDestroy()
{
	if (FAILED(WaitForGPUComplete())) { OutputDebugString(L"OnDestroy():WaitForGPUComplete() Failed\n"); }

	ReleaseObjects();

	::CloseHandle(m_hdFenceEvent);

	m_cpdxgiSwapChain->SetFullscreenState(false, nullptr);

#ifdef _DEBUG
	ComPtr<IDXGIDebug1> pdxgiDebug;
	if (SUCCEEDED(DXGIGetDebugInterface1(0, IID_PPV_ARGS(pdxgiDebug.GetAddressOf()))))
	{
		HRESULT hr = pdxgiDebug->ReportLiveObjects(DXGI_DEBUG_ALL, DXGI_DEBUG_RLO_DETAIL);
		if (FAILED(hr)) { OutputDebugString(L"ReportLiveObjectsFailed\n"); }
	}
	else { OutputDebugString(L"DXGIDebugInterfaceFailedToGet\n"); }
#endif
}

HRESULT CGameFramework::CreateSwapChain()
{
	RECT rc;
	if (!::GetClientRect(m_hWnd, &rc)) { return E_FAIL; }

	m_nClientW = rc.right - rc.left;
	m_nClientH = rc.bottom - rc.top;

	SetViewportScissorRect(rc);

	//swapchain
	DXGI_SWAP_CHAIN_DESC swapChainDesc;
	::ZeroMemory(&swapChainDesc, sizeof(DXGI_SWAP_CHAIN_DESC));
	swapChainDesc.BufferCount = m_nSwapChainBuffers;
	swapChainDesc.BufferDesc.Width = m_nClientW;
	swapChainDesc.BufferDesc.Height = m_nClientH;
	swapChainDesc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	swapChainDesc.BufferDesc.RefreshRate.Numerator = 60;
	swapChainDesc.BufferDesc.RefreshRate.Denominator = 1;
	swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_FLIP_DISCARD;
	swapChainDesc.OutputWindow = m_hWnd;
	swapChainDesc.SampleDesc.Count = 1;
	swapChainDesc.SampleDesc.Quality = 0;
	swapChainDesc.Windowed = true;
	swapChainDesc.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;

	ComPtr<IDXGISwapChain> SwapChain;
	HRESULT hr = m_cpdxgiFactory->CreateSwapChain(m_cpCommandQueue.Get(), &swapChainDesc, SwapChain.GetAddressOf());
	if (FAILED(hr)) { OutputDebugString(L"SwapChainCreationFailed\n"); return hr; }

	hr = SwapChain.As(&m_cpdxgiSwapChain);
	if (FAILED(hr)) { OutputDebugString(L"SwapChainCastingFailed\n"); return hr; }

	m_nSwapChainBufferIndex = m_cpdxgiSwapChain->GetCurrentBackBufferIndex();

	hr = m_cpdxgiFactory->MakeWindowAssociation(m_hWnd, DXGI_MWA_NO_ALT_ENTER);
	if (FAILED(hr)) { OutputDebugString(L"FullscreenShortcutDisablingFailed\n"); return hr; }

#ifndef _WITH_SWAPCHAIN_FULLSCREEN_STATE
	hr = CreateRTV();
	if (FAILED(hr)) { OutputDebugString(L"CreateSwapChain(): CreateRTV() Failed\n"); return hr; }
#endif

	return S_OK;
}

HRESULT CGameFramework::CreateRTVDSVDescHeaps()
{
	D3D12_DESCRIPTOR_HEAP_DESC descHeapDesc;
	descHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_RTV;
	descHeapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_NONE;
	descHeapDesc.NodeMask = 0;
	descHeapDesc.NumDescriptors = m_nSwapChainBuffers + 1; //0, 1: 백 버퍼, 2: 씬 렌더 타겟

	HRESULT hr = m_cpDevice->CreateDescriptorHeap(&descHeapDesc, IID_PPV_ARGS(m_cpRTVDescHeap.GetAddressOf()));
	if (FAILED(hr)) { OutputDebugString(L"RTVDescHeapCreationFailed\n"); return hr; }

	m_nRTVDescIncrementSize = m_cpDevice->GetDescriptorHandleIncrementSize(D3D12_DESCRIPTOR_HEAP_TYPE_RTV);

	descHeapDesc.NumDescriptors = 1;
	descHeapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_DSV;

	hr = m_cpDevice->CreateDescriptorHeap(&descHeapDesc, IID_PPV_ARGS(m_cpDSVDescHeap.GetAddressOf()));
	if (FAILED(hr)) { OutputDebugString(L"DSVDescHeapCreationFailed\n");  return hr; }

	return S_OK;
}

HRESULT CGameFramework::CreateDevice()
{
	HRESULT hr;
	UINT nDXGIFactoryFlags = 0;

#ifdef _DEBUG
	ComPtr<ID3D12Debug1> pDebug;
	if (SUCCEEDED(D3D12GetDebugInterface(IID_PPV_ARGS(pDebug.GetAddressOf()))))
	{
		pDebug->EnableDebugLayer();
	}
	else { OutputDebugString(L"ID3D12DebugLayerEnableFailed\n"); }
	nDXGIFactoryFlags |= DXGI_CREATE_FACTORY_DEBUG;
#endif

	hr = ::CreateDXGIFactory2(nDXGIFactoryFlags, IID_PPV_ARGS(m_cpdxgiFactory.GetAddressOf()));
	if (FAILED(hr)) { OutputDebugString(L"FactoryCreationFailed\n"); return hr; }
	else {
		ComPtr<IDXGIAdapter1> pd3dAdapter;

		for (UINT i = 0; DXGI_ERROR_NOT_FOUND != m_cpdxgiFactory->EnumAdapters1(i, pd3dAdapter.ReleaseAndGetAddressOf()); ++i) {
			DXGI_ADAPTER_DESC1 adapterDesc;
			pd3dAdapter->GetDesc1(&adapterDesc);
			//소프트웨어 어댑터인 경우 스킵
			if (adapterDesc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE) continue;
			else if (SUCCEEDED(D3D12CreateDevice(pd3dAdapter.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(m_cpDevice.GetAddressOf())))) {
				break;
			}
		}

		if (!m_cpDevice)
		{
			hr = m_cpdxgiFactory->EnumWarpAdapter(IID_PPV_ARGS(pd3dAdapter.ReleaseAndGetAddressOf()));
			if (FAILED(hr)) { OutputDebugString(L"WARPAdapterEnumerationFailed\n");	return hr; }
			hr = D3D12CreateDevice(pd3dAdapter.Get(), D3D_FEATURE_LEVEL_12_0, IID_PPV_ARGS(m_cpDevice.GetAddressOf()));
			if (FAILED(hr)) { OutputDebugString(L"DeviceCreation(WARPAdapter)Failed\n"); return hr; }
		}

		D3D12_FEATURE_DATA_MULTISAMPLE_QUALITY_LEVELS d3dMsaaQualityLevels;
		d3dMsaaQualityLevels.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		d3dMsaaQualityLevels.SampleCount = 4;
		d3dMsaaQualityLevels.Flags = D3D12_MULTISAMPLE_QUALITY_LEVELS_FLAG_NONE;
		d3dMsaaQualityLevels.NumQualityLevels = 0;
		m_cpDevice->CheckFeatureSupport(D3D12_FEATURE_MULTISAMPLE_QUALITY_LEVELS, &d3dMsaaQualityLevels, sizeof(D3D12_FEATURE_DATA_MULTISAMPLE_QUALITY_LEVELS));
		m_nMsaa4xQualityLevels = d3dMsaaQualityLevels.NumQualityLevels;
		m_bMsaaEnable = m_nMsaa4xQualityLevels ? true : false;

		hr = m_cpDevice->CreateFence(0, D3D12_FENCE_FLAG_NONE, IID_PPV_ARGS(m_cpFence.GetAddressOf()));
		if (FAILED(hr)) { OutputDebugString(L"FenceCreationFailed\n"); return hr; }

		m_hdFenceEvent = ::CreateEvent(NULL, false, NULL, NULL);
		if (m_hdFenceEvent == NULL) { OutputDebugString(L"FenceEventCreationFailed\n"); return E_FAIL; }

	}

	return S_OK;
}

HRESULT CGameFramework::CreateCommandQueueList()
{
	D3D12_COMMAND_QUEUE_DESC cmdQueueDesc;
	::ZeroMemory(&cmdQueueDesc, sizeof(D3D12_COMMAND_QUEUE_DESC));
	cmdQueueDesc.Flags = D3D12_COMMAND_QUEUE_FLAG_NONE;
	cmdQueueDesc.Type = D3D12_COMMAND_LIST_TYPE_DIRECT;

	HRESULT hr = m_cpDevice->CreateCommandQueue(&cmdQueueDesc, IID_PPV_ARGS(m_cpCommandQueue.GetAddressOf()));
	if (FAILED(hr)) { OutputDebugString(L"CommandQueueCreationFailed\n"); return hr; }
	hr = m_cpDevice->CreateCommandAllocator(D3D12_COMMAND_LIST_TYPE_DIRECT, IID_PPV_ARGS(m_cpCommandAllocator.GetAddressOf()));
	if (FAILED(hr)) { OutputDebugString(L"CommandAllocatorCreationFailed\n"); return hr;	}
	hr = m_cpDevice->CreateCommandList(0, D3D12_COMMAND_LIST_TYPE_DIRECT, m_cpCommandAllocator.Get(), NULL, IID_PPV_ARGS(m_cpCommandList.GetAddressOf()));
	if (FAILED(hr)) { OutputDebugString(L"CommandListCreationFailed\n"); return hr; }

	hr = m_cpCommandList->Close();
	if (FAILED(hr)) { OutputDebugString(L"CommandListCloseFailed\n"); return hr; }

	return S_OK;
}

void CGameFramework::SetViewportScissorRect(const RECT& rc)
{
	m_viewport.TopLeftX = 0;
	m_viewport.TopLeftY = 0;
	m_viewport.Width = (float)m_nClientW;
	m_viewport.Height = (float)m_nClientH;
	m_viewport.MinDepth = 0;
	m_viewport.MaxDepth = 1;

	m_scissorRect = rc;
}

HRESULT CGameFramework::CreateRTV()
{
	D3D12_CPU_DESCRIPTOR_HANDLE RTVDescHandle = m_cpRTVDescHeap->GetCPUDescriptorHandleForHeapStart();
	HRESULT hr;
	for (UINT i = 0; i < m_nSwapChainBuffers; ++i)
	{
		hr = m_cpdxgiSwapChain->GetBuffer(i, IID_PPV_ARGS(m_cpSwapChainBackBuffers[i].ReleaseAndGetAddressOf()));
		if (FAILED(hr))	{ OutputDebugString(L"SwapChainGetBufferFailed\n");	return hr; }

		m_cpDevice->CreateRenderTargetView(m_cpSwapChainBackBuffers[i].Get(), nullptr, RTVDescHandle);
		RTVDescHandle.ptr += m_nRTVDescIncrementSize;
	}

	return S_OK;
}

HRESULT CGameFramework::CreateDSV()
{
	D3D12_RESOURCE_DESC ResourceDesc;
	ResourceDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	ResourceDesc.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	ResourceDesc.Alignment = 0;
	ResourceDesc.Width = m_nClientW;
	ResourceDesc.Height = m_nClientH;
	ResourceDesc.DepthOrArraySize = 1;
	ResourceDesc.MipLevels = 1;
	ResourceDesc.SampleDesc.Count = 1;
	ResourceDesc.SampleDesc.Quality = 0;
	ResourceDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;
	ResourceDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_DEPTH_STENCIL;

	D3D12_HEAP_PROPERTIES HeapProperties;
	::ZeroMemory(&HeapProperties, sizeof(D3D12_HEAP_PROPERTIES));
	HeapProperties.Type = D3D12_HEAP_TYPE_DEFAULT;
	HeapProperties.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN;
	HeapProperties.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN;
	HeapProperties.CreationNodeMask = 1;
	HeapProperties.VisibleNodeMask = 1;

	D3D12_CLEAR_VALUE ClearValue;
	ClearValue.Format = DXGI_FORMAT_D24_UNORM_S8_UINT;
	ClearValue.DepthStencil.Depth = 1.0f;
	ClearValue.DepthStencil.Stencil = 0;

	HRESULT hr = m_cpDevice->CreateCommittedResource(
		&HeapProperties, D3D12_HEAP_FLAG_NONE,
		&ResourceDesc, D3D12_RESOURCE_STATE_DEPTH_WRITE,
		&ClearValue, IID_PPV_ARGS(m_cpDepthStencilBuffer.ReleaseAndGetAddressOf()));
	if (FAILED(hr)) { OutputDebugString(L"CreateDSV(): CreateCommittedResource() Failed\n"); return hr; }

	D3D12_CPU_DESCRIPTOR_HANDLE DSVDescHandle = m_cpDSVDescHeap->GetCPUDescriptorHandleForHeapStart();
	m_cpDevice->CreateDepthStencilView(m_cpDepthStencilBuffer.Get(), nullptr, DSVDescHandle);

	return S_OK;
}

HRESULT CGameFramework::BuildObjects()
{
	HRESULT hr = m_cpCommandList->Reset(m_cpCommandAllocator.Get(), NULL);
	if (FAILED(hr)) return hr;
	
	m_upComputeShader = std::make_unique<CComputeShader>();
	if (FAILED(m_upComputeShader->CreateRootSignature(m_cpDevice)))		return false;
	if (FAILED(m_upComputeShader->CreateComputePSO(m_cpDevice)))		return false;

	//--------------------------------
	// [아래 코드는 AI로 구현됨]
	const GraphicsResources graphics{ m_cpDevice, m_cpCommandList, *m_upDescHeapAllocator };

	// Constant buffers shared by the render passes
	hr = m_frameConstants.Create(graphics);
	if (FAILED(hr)) return hr;

	// Game scenes
	for (const std::shared_ptr<CGameScene>& scene : { m_spTankScene, m_spHelicopterScene })
	{
		hr = scene->InitScene(graphics.device);
		if (FAILED(hr)) return hr;

		hr = scene->BuildObjects(graphics);
		if (FAILED(hr)) return hr;
	}

	// 메뉴 씬에서 공유할 UI 셰이더 생성
	std::shared_ptr<CGraphicsShader> spUiShader = std::make_shared<CGraphicsShader>();
	hr = spUiShader->CreateGraphicsPSO(graphics.device);
	if (FAILED(hr)) return hr;

	// 메인 메뉴, 스테이지 선택, 조작법 씬 생성
	m_spMainMenuScene = std::make_shared<CMainMenuScene>(spUiShader);
	m_spStageSelectScene = std::make_shared<CStageSelectScene>(spUiShader);
	m_spTutorialScene = std::make_shared<CPortingTutorialScene>(spUiShader);
	ResizeUi();

	for (const std::shared_ptr<CUiScene>& scene : { m_spMainMenuScene, m_spStageSelectScene, m_spTutorialScene })
	{
		hr = scene->BuildObjects(graphics);
		if (FAILED(hr)) return hr;
	}
	//--------------------------------

	hr = m_cpCommandList->Close();
	if (FAILED(hr)) return hr;
	ComPtr<ID3D12CommandList> cpCommandList[] = { m_cpCommandList.Get() };
	m_cpCommandQueue->ExecuteCommandLists(1, cpCommandList->GetAddressOf());

	hr = WaitForGPUComplete();
	if (FAILED(hr)) return hr;

	ReleaseUploadBuffers();

	//-----------------------------------
	//[아래 코드는 AI로 구현됨]
	m_wpCurrentScene = m_spMainMenuScene;
	//-----------------------------------

	return S_OK;
}

void CGameFramework::ReleaseUploadBuffers()
{
	//m_wpCurrentScene->ReleaseObjectsUploadBuffer();
	m_spTankScene->ReleaseUploadBuffers();
	//-----------------------------------
	//[아래 코드는 AI로 구현됨]
	m_spHelicopterScene->ReleaseUploadBuffers();
	for (const std::shared_ptr<CUiScene>& scene : { m_spMainMenuScene, m_spStageSelectScene, m_spTutorialScene })
		scene->ReleaseUploadBuffers();
	//-----------------------------------
}

void CGameFramework::ReleaseObjects()
{
	m_frameConstants.Release();
	m_wpCurrentScene.reset();
	//-----------------------------------
	//[아래 코드는 AI로 구현됨]
	m_spTankScene.reset();
	m_spHelicopterScene.reset();
	m_spMainMenuScene.reset();
	m_spStageSelectScene.reset();
	m_spTutorialScene.reset();
	//-----------------------------------
	m_upComputeShader.reset();
	m_cpSceneTexture.Reset();
	m_cpPostProcessTexture.Reset();
}

void CGameFramework::ProcessInput()
{
	//-----------------------------------
	//[아래 코드는 AI로 구현됨]
	UCHAR keys[256]{};
	if (!::GetKeyboardState(keys)) ZeroMemory(keys, sizeof(keys));
	//-----------------------------------
	if ((keys[VK_F1] & 0x80) && !m_bF1KeyUp)
	{
		m_bEnableFXAA = !m_bEnableFXAA;
		m_bF1KeyUp = true;
	}
	else if (!(keys[VK_F1] & 0x80))
	{
		m_bF1KeyUp = false;
	}

#if _DEBUG
	bool setShadowPSO = false;
	if (keys[VK_OEM_PLUS] & 0x80) { config::stage::ShadowMapBias += 10; setShadowPSO = true; OutputDebugString((std::to_wstring(config::stage::ShadowMapBias) + L"\n").c_str()); }
	if (keys[VK_OEM_MINUS] & 0x80) { config::stage::ShadowMapBias -= 10;  setShadowPSO = true; OutputDebugString((std::to_wstring(config::stage::ShadowMapBias) + L"\n").c_str()); }
	if (keys[VK_OEM_4] & 0x80) { config::stage::ShadowMapSlopedScaledDepthBias += 0.005f; setShadowPSO = true; OutputDebugString((std::to_wstring(config::stage::ShadowMapSlopedScaledDepthBias) + L"\n").c_str());}
	if (keys[VK_OEM_6] & 0x80) { config::stage::ShadowMapSlopedScaledDepthBias -= 0.005f; setShadowPSO = true; OutputDebugString((std::to_wstring(config::stage::ShadowMapSlopedScaledDepthBias) + L"\n").c_str());}
	if (keys[VK_OEM_1] & 0x80) {config::stage::directionalLightDistance += 20.0f; OutputDebugString((std::to_wstring(config::stage::directionalLightDistance) + L"\n").c_str()); }
	if (keys[VK_OEM_7] & 0x80) { config::stage::directionalLightDistance = (std::max)(50.0f, config::stage::directionalLightDistance - 20.0f); OutputDebugString((std::to_wstring(config::stage::directionalLightDistance) + L"\n").c_str()); }
	if (setShadowPSO)
	{
		auto scene = m_wpCurrentScene.lock();
		if (scene) scene->ResetShadowPSO(m_cpDevice, config::stage::ShadowMapBias, config::stage::ShadowMapSlopedScaledDepthBias);
	}
#endif

	if (const std::shared_ptr<CScene> scene = m_wpCurrentScene.lock()) scene->ProcessInput(keys, m_timer.GetTimeElapsed());
}

//-----------------------------------
//[아래 코드는 AI로 구현됨]
void CGameFramework::AnimateObjects()
{
	if (const std::shared_ptr<CScene> scene = m_wpCurrentScene.lock())
	{
		scene->Update(m_timer.GetTimeElapsed());
		scene->CheckStageTransition(*this);
	}
}
//-----------------------------------

void CGameFramework::FrameAdvance()
{
	if (m_bStopRender) return;

	m_timer.Tick(0.0f);

	ProcessInput();

	AnimateObjects();

	//명령 할당자와 리스트 리셋
	HRESULT hr = m_cpCommandAllocator->Reset();
	if (FAILED(hr)) { OutputDebugString(L"CommandAllocatorResetFailed\n"); return; }
	hr = m_cpCommandList->Reset(m_cpCommandAllocator.Get(), nullptr);
	if (FAILED(hr)) { OutputDebugString(L"CommandListResetFailed\n"); return; }

	//SRV Desc Heap 설정(모든 텍스쳐 통합), 상수 버퍼 순번 초기화
	m_cpCommandList->SetDescriptorHeaps(1, m_upDescHeapAllocator->GetDescriptorHeap());
	m_frameConstants.BeginFrame();

	//===================================================================
	//PASS 1 :: Shadow
	if (std::shared_ptr<CScene> scene = m_wpCurrentScene.lock())
		scene->DrawShadowPass(m_frameConstants);

	//===================================================================
	//PASS 2 :: Scene
	//메인 렌더 타겟과 뷰포트 복구
	m_cpCommandList->RSSetViewports(1, &m_viewport);
	m_cpCommandList->RSSetScissorRects(1, &m_scissorRect);

	//SceneTexture를 렌더 타겟으로 전환
	D3D12_RESOURCE_BARRIER ResourceBarrier = MakeTransitionBarrier(
		m_cpSceneTexture,
		D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
		D3D12_RESOURCE_STATE_RENDER_TARGET);
	m_cpCommandList->ResourceBarrier(1, &ResourceBarrier);

	//RTV를 백버퍼가 아닌 2번(m_cpSceneTexture)으로 설정
	D3D12_CPU_DESCRIPTOR_HANDLE sceneRtvHandle = m_cpRTVDescHeap->GetCPUDescriptorHandleForHeapStart();
	sceneRtvHandle.ptr += (m_nSwapChainBuffers * m_nRTVDescIncrementSize);
	D3D12_CPU_DESCRIPTOR_HANDLE dsvHandle = m_cpDSVDescHeap->GetCPUDescriptorHandleForHeapStart();
	m_cpCommandList->OMSetRenderTargets(1, &sceneRtvHandle, TRUE, &dsvHandle);

	float clearColor[4] = { 110 / 255.0f, 95 / 255.0f, 70 / 255.0f, 1.0f};
	m_cpCommandList->ClearRenderTargetView(sceneRtvHandle, clearColor, 0, NULL);
	m_cpCommandList->ClearDepthStencilView(
		dsvHandle,
		D3D12_CLEAR_FLAG_DEPTH | D3D12_CLEAR_FLAG_STENCIL,
		1.0f, 0, 0, NULL);

	if (std::shared_ptr<CScene> scene = m_wpCurrentScene.lock())
		scene->DrawScene(m_frameConstants);

	//===================================================================
	//PASS(Compute) :: Post Process
	// Compute
	//씬 텍스쳐를 논 픽셀쉐이더 리소스로 전환
	//후처리 텍스쳐를 카피 소스에서 무순서 접근으로 전환(후처리 진행을 위해)
	D3D12_RESOURCE_BARRIER csBarriers[2] =
	{
		MakeTransitionBarrier(m_cpSceneTexture,
			D3D12_RESOURCE_STATE_RENDER_TARGET, D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE),
		MakeTransitionBarrier(m_cpPostProcessTexture,
			D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_UNORDERED_ACCESS)
	};
	m_cpCommandList->ResourceBarrier(2, csBarriers);

	//Compute Shader 실행 (FXAA)
	m_upComputeShader->SetComputePipeline(m_cpCommandList);
	m_cpCommandList->SetComputeRootDescriptorTable(0, m_sceneSRV.gpuHandle);
	m_cpCommandList->SetComputeRootDescriptorTable(1, m_postProcessUAV.gpuHandle);
	UINT enableFXAA = m_bEnableFXAA;
	m_cpCommandList->SetComputeRoot32BitConstants(2, 1, &enableFXAA, 0);
	// +7해서 8배수로 올림하여 Dispatch
	m_cpCommandList->Dispatch((m_nClientW + 7) / 8, (m_nClientH + 7) / 8, 1);

	//결과 텍스쳐를 백버퍼로 복사, Present 복귀
	D3D12_RESOURCE_BARRIER copyBarriers[2] =
	{
		MakeTransitionBarrier(m_cpPostProcessTexture,
			D3D12_RESOURCE_STATE_UNORDERED_ACCESS, D3D12_RESOURCE_STATE_COPY_SOURCE),
		MakeTransitionBarrier(m_cpSwapChainBackBuffers[m_nSwapChainBufferIndex],
			D3D12_RESOURCE_STATE_PRESENT, D3D12_RESOURCE_STATE_COPY_DEST)
	};
	m_cpCommandList->ResourceBarrier(2, copyBarriers);

	m_cpCommandList->CopyResource(
		m_cpSwapChainBackBuffers[m_nSwapChainBufferIndex].Get(),
		m_cpPostProcessTexture.Get());

	ResourceBarrier = MakeTransitionBarrier(
		m_cpSwapChainBackBuffers[m_nSwapChainBufferIndex],
		D3D12_RESOURCE_STATE_COPY_DEST,
		D3D12_RESOURCE_STATE_PRESENT);
	m_cpCommandList->ResourceBarrier(1, &ResourceBarrier);

	hr = m_cpCommandList->Close();
	if (FAILED(hr)) {
		OutputDebugString(L"FrameAdvance(): Close() Failed\n");
		PostQuitMessage(0);
		return;
	}

	ComPtr<ID3D12CommandList> cpCommandList[] = { m_cpCommandList.Get() };
	m_cpCommandQueue->ExecuteCommandLists(1, cpCommandList->GetAddressOf());
	//Fence
	hr = WaitForGPUComplete();
	if (FAILED(hr)) {
		OutputDebugString(L"FrameAdvance(): WaitForGPUComplete() Failed\n");
		PostQuitMessage(0);
		return;
	}

	m_cpdxgiSwapChain->Present(0, 0);

	MoveToNextFrame();

	m_timer.GetFrameRate(m_wsTitle);
	::SetWindowText(m_hWnd, m_wsTitle.c_str());
}

HRESULT CGameFramework::WaitForGPUComplete()
{
	UINT64 FenceValue = ++m_nFenceValues;

	HRESULT hr = m_cpCommandQueue->Signal(m_cpFence.Get(), FenceValue);
	if (FAILED(hr)) { OutputDebugString(L"FenceValueSettingFailed\n"); return hr; }
	else {
		if (m_cpFence->GetCompletedValue() < FenceValue) {
			hr = m_cpFence->SetEventOnCompletion(FenceValue, m_hdFenceEvent);
			if (FAILED(hr)) { OutputDebugString(L"FenceEventSetFailed\n"); return hr; }

			if (::WaitForSingleObject(m_hdFenceEvent, INFINITE) != WAIT_OBJECT_0) {	OutputDebugString(L"WaitForSingleObjectFailed\n"); return E_FAIL; }
		}
	}
	return S_OK;
}

void CGameFramework::ChangeSwapChainState()
{
}

HRESULT CGameFramework::ResizeBackBuffers(WPARAM wParam)
{
	RECT rect;
	if (!::GetClientRect(m_hWnd, &rect)) { return E_FAIL; }

	m_nClientW = rect.right - rect.left;
	m_nClientH = rect.bottom - rect.top;

	SetViewportScissorRect(rect);

	if (wParam == SIZE_MINIMIZED || m_nClientW == 0 || m_nClientH == 0)
	{
		m_bStopRender = true;
	}
	else
	{
		HRESULT hr = WaitForGPUComplete();
		if (FAILED(hr)) { OutputDebugString(L"ResizeBackBuffers(): WaitForGPUComplete() Failed\n"); return hr; }

		for (int i = 0; i < m_nSwapChainBuffers; ++i)
		{
			m_cpSwapChainBackBuffers[i].Reset();
		}
		m_cpDepthStencilBuffer.Reset();
		m_cpSceneTexture.Reset();
		m_cpPostProcessTexture.Reset();

		hr = m_cpdxgiSwapChain->ResizeBuffers(
			m_nSwapChainBuffers,
			m_nClientW,
			m_nClientH,
			DXGI_FORMAT_R8G8B8A8_UNORM,
			DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH
		);
		if (FAILED(hr)) { OutputDebugString(L"ResizeBackBuffers(): ResizeBuffers() Failed\n"); return hr; }

		m_nSwapChainBufferIndex = m_cpdxgiSwapChain->GetCurrentBackBufferIndex();

		hr = CreateRTV();
		if (FAILED(hr)) { OutputDebugString(L"ResizeBackBuffers(): CreateRTV() Failed\n"); return hr; }

		hr = CreateDSV();
		if (FAILED(hr)) { OutputDebugString(L"ResizeBackBuffers(): CreateDSV() Failed\n"); return hr; }

		if (m_cpSceneTexture || m_sceneSRV.cpuHandle.ptr != 0)
		{
			hr = CreatePostProcessTextures();
			if (FAILED(hr)) return hr;
		}

		m_wpCurrentScene.lock()->WindowResized(m_nClientW, m_nClientH);
		//-----------------------------------
		//[아래 코드는 AI로 구현됨]
		ResizeUi();
		//-----------------------------------

		m_timer.Reset();

		m_bStopRender = false;
	}

	return S_OK;
}

void CGameFramework::MoveToNextFrame()
{
	m_nSwapChainBufferIndex = m_cpdxgiSwapChain->GetCurrentBackBufferIndex();

	//UINT64 FenceValue = ++m_nFenceValues[m_nSwapChainBufferIndex];
	//HRESULT hr = m_cpCommandQueue->Signal(m_cpFence.Get(), FenceValue);
	//if (m_cpFence->GetCompletedValue() < FenceValue) {
	//	hr = m_cpFence->SetEventOnCompletion(FenceValue, m_hdFenceEvent);
	//	if (FAILED(hr))
	//	{
	//		OutputDebugString(L"FenceEventSetFailed\n");
	//	}
	//	::WaitForSingleObject(m_hdFenceEvent, INFINITE);
	//}
}

void CGameFramework::OnProcessingMouseMessage(HWND hWnd, UINT nMessageID, WPARAM wParam, LPARAM lParam)
{
}

void CGameFramework::OnProcessingKeyboardMessage(HWND hWnd, UINT nMessageID, WPARAM wParam, LPARAM lParam)
{
}

LRESULT CGameFramework::OnProcessingWindowMessage(HWND hWnd, UINT nMessageID, WPARAM wParam, LPARAM lParam)
{
	//-----------------------------------
	//[아래 코드는 AI로 구현됨]
	ProcessSceneMessage(hWnd, nMessageID, wParam, lParam);
	//-----------------------------------
	return LRESULT();
}

//-----------------------------------
//[아래 코드는 AI로 구현됨]
void CGameFramework::OpenStageSelect()
{
	m_wpCurrentScene = m_spStageSelectScene;
}
//-----------------------------------

//-----------------------------------
//[아래 코드는 AI로 구현됨]
void CGameFramework::OpenTutorial()
{
	m_wpCurrentScene = m_spTutorialScene;
}
//-----------------------------------

//-----------------------------------
//[아래 코드는 AI로 구현됨]
void CGameFramework::RequestExit()
{
	PostMessageW(m_hWnd, WM_CLOSE, 0, 0);
}
//-----------------------------------

//-----------------------------------
//[아래 코드는 AI로 구현됨]
void CGameFramework::EnterStage(EGameStage stage)
{
	const std::shared_ptr<CGameScene>& spScene = stage == EGameStage::TankBattle ? m_spTankScene : m_spHelicopterScene;
	spScene->WindowResized(m_nClientW, m_nClientH);
	spScene->BeginStage(stage);
	m_wpCurrentScene = spScene;
}
//-----------------------------------

//-----------------------------------
//[아래 코드는 AI로 구현됨]
void CGameFramework::ResizeUi()
{
	for (const std::shared_ptr<CUiScene>& scene : { m_spMainMenuScene, m_spStageSelectScene, m_spTutorialScene })
		scene->ResizeUi(m_nClientW, m_nClientH);
}
//-----------------------------------

//-----------------------------------
//[아래 코드는 AI로 구현됨]
void CGameFramework::ProcessSceneMessage(HWND hWnd, UINT message, WPARAM key, LPARAM data)
{
	const std::shared_ptr<CScene> scene = m_wpCurrentScene.lock();
	if (!scene || hWnd != m_hWnd) return;
	if (message == WM_KEYDOWN && (static_cast<ULONG_PTR>(data) & (1u << 30)) == 0)
		scene->KeyPressed(key, *this);
	else if (message == WM_LBUTTONDOWN)
		scene->Click(GET_X_LPARAM(data), GET_Y_LPARAM(data), *this);
}

HRESULT CGameFramework::CreatePostProcessTextures()
{
	D3D12_HEAP_PROPERTIES heapProps{};
	heapProps.Type = D3D12_HEAP_TYPE_DEFAULT;
	heapProps.CreationNodeMask = 1;
	heapProps.VisibleNodeMask = 1;

	D3D12_RESOURCE_DESC texDesc{};
	texDesc.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D;
	texDesc.Width = m_nClientW;
	texDesc.Height = m_nClientH;
	texDesc.DepthOrArraySize = 1;
	texDesc.MipLevels = 1;
	texDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	texDesc.SampleDesc.Count = 1;
	texDesc.Layout = D3D12_TEXTURE_LAYOUT_UNKNOWN;

	//Scene Render Target (RTV + SRV)
	texDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
	D3D12_CLEAR_VALUE clearVal{};
	clearVal.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	float clearColor[4] = { 110 / 255.0f, 95 / 255.0f, 70 / 255.0f, 1.0f };
	::memcpy(&clearVal.Color, clearColor, sizeof(clearColor));

	HRESULT hr = m_cpDevice->CreateCommittedResource(
		&heapProps,
		D3D12_HEAP_FLAG_NONE,
		&texDesc,
		D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE,
		&clearVal,
		IID_PPV_ARGS(m_cpSceneTexture.ReleaseAndGetAddressOf()));
	if (FAILED(hr)) return hr;

	//RTV는 2번 슬롯에 생성
	D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle =
		m_cpRTVDescHeap->GetCPUDescriptorHandleForHeapStart();
	rtvHandle.ptr += m_nSwapChainBuffers * m_nRTVDescIncrementSize;
	m_cpDevice->CreateRenderTargetView(m_cpSceneTexture.Get(), nullptr, rtvHandle);

	//SRV 생성
	D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
	srvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
	srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	srvDesc.Texture2D.MipLevels = 1;
	m_cpDevice->CreateShaderResourceView(
		m_cpSceneTexture.Get(),
		&srvDesc,
		m_sceneSRV.cpuHandle);

	//Post Process Output (UAV)
	texDesc.Flags = D3D12_RESOURCE_FLAG_ALLOW_UNORDERED_ACCESS;
	hr = m_cpDevice->CreateCommittedResource(
		&heapProps,
		D3D12_HEAP_FLAG_NONE,
		&texDesc,
		D3D12_RESOURCE_STATE_COPY_SOURCE,
		nullptr,
		IID_PPV_ARGS(m_cpPostProcessTexture.ReleaseAndGetAddressOf()));
	if (FAILED(hr)) return hr;

	D3D12_UNORDERED_ACCESS_VIEW_DESC uavDesc{};
	uavDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	uavDesc.ViewDimension = D3D12_UAV_DIMENSION_TEXTURE2D;
	m_cpDevice->CreateUnorderedAccessView(
		m_cpPostProcessTexture.Get(),
		nullptr,
		&uavDesc,
		m_postProcessUAV.cpuHandle);

	return S_OK;
}
//-----------------------------------
