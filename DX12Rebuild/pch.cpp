#include "pch.h"

HRESULT CreateBufferResource(
	const ComPtr<ID3D12Device>& cpDevice,
	const ComPtr<ID3D12GraphicsCommandList>& cpCommandList,
	ComPtr<ID3D12Resource>& buffer,
	const void* pData,
	size_t dataSize,
    D3D12_HEAP_TYPE heapType,
	D3D12_RESOURCE_STATES resourceStates,
    ComPtr<ID3D12Resource>* pUploadBuffer,
    D3D12_RESOURCE_DESC* resourceDesc
	)
{
    D3D12_HEAP_PROPERTIES heapProperties;
    ::ZeroMemory(&heapProperties, sizeof(D3D12_HEAP_PROPERTIES));
    heapProperties.Type = heapType;
    heapProperties.CPUPageProperty = D3D12_CPU_PAGE_PROPERTY_UNKNOWN;
    heapProperties.MemoryPoolPreference = D3D12_MEMORY_POOL_UNKNOWN;
    heapProperties.CreationNodeMask = 1;
    heapProperties.VisibleNodeMask = 1;

    D3D12_RESOURCE_DESC resDesc;
    if (resourceDesc)
    {
        resDesc = *resourceDesc;
    }
    else
    {
        resDesc.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER;
        resDesc.Alignment = 0;
        resDesc.Width = dataSize;
        resDesc.Height = 1;
        resDesc.DepthOrArraySize = 1;
        resDesc.MipLevels = 1;
        resDesc.Format = DXGI_FORMAT_UNKNOWN;
        resDesc.SampleDesc.Count = 1;
        resDesc.SampleDesc.Quality = 0;
        resDesc.Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR;
        resDesc.Flags = D3D12_RESOURCE_FLAG_NONE;
    }

    //리소스 초기 상태 설정
    //디폴트: 생성될 버퍼가 COPY_DEST임
    //업로드: 생성될 버퍼가 GENERIC_READ임
    //리드백: 생성될 버퍼가 COPY_DEST임
    D3D12_RESOURCE_STATES initialState = D3D12_RESOURCE_STATE_COPY_DEST;
    if (heapType == D3D12_HEAP_TYPE_UPLOAD) initialState = D3D12_RESOURCE_STATE_GENERIC_READ;
    else if (heapType == D3D12_HEAP_TYPE_READBACK) initialState = D3D12_RESOURCE_STATE_COPY_DEST;

    //버퍼 생성
	HRESULT hr = cpDevice->CreateCommittedResource(
		&heapProperties,
		D3D12_HEAP_FLAG_NONE,
		&resDesc,
		initialState,
		nullptr,
		IID_PPV_ARGS(buffer.ReleaseAndGetAddressOf())
	);
	if (FAILED(hr)) { OutputDebugString(L"CreateCommittedResource(): CreateCommittedResource() Failed\n"); return hr; }

    if (pData)
    {
        switch (heapType)
        {
        case D3D12_HEAP_TYPE_DEFAULT:
        {
            //업로드 버퍼 생성
            heapProperties.Type = D3D12_HEAP_TYPE_UPLOAD;
            hr = cpDevice->CreateCommittedResource(
                &heapProperties,
                D3D12_HEAP_FLAG_NONE,
                &resDesc,
                D3D12_RESOURCE_STATE_GENERIC_READ,
                nullptr,
                IID_PPV_ARGS(pUploadBuffer->ReleaseAndGetAddressOf())
            );
            if (FAILED(hr)) { OutputDebugString(L"CreateCommittedResource(): CreateCommittedResource() Failed\n"); return hr; }

            //업로드 버퍼에 데이터 업로드
            D3D12_RANGE range = { 0, 0 };
            UINT8* dataBegin = nullptr;
            hr = (*pUploadBuffer)->Map(0, &range, (void**)&dataBegin);
            if (FAILED(hr)) { OutputDebugString(L"CreateCommittedResource(): CreateCommittedResource() Failed\n"); return hr; }
            memcpy(dataBegin, pData, dataSize);
            (*pUploadBuffer)->Unmap(0, NULL);

            //디폴트 버퍼에 데이터 복사
            cpCommandList->CopyResource(buffer.Get(), pUploadBuffer->Get());

            //리소스 배리어(DEFAULT 버퍼에 대한)
            //이전 상태는 COPY_DEST
            //정점/상수 버퍼 상태로 전환
            D3D12_RESOURCE_BARRIER resBarrier;
            ::ZeroMemory(&resBarrier, sizeof(D3D12_RESOURCE_BARRIER));
            resBarrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
            resBarrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
            resBarrier.Transition.pResource = buffer.Get();
            resBarrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
            resBarrier.Transition.StateBefore = initialState;
            resBarrier.Transition.StateAfter = resourceStates;
            cpCommandList->ResourceBarrier(1, &resBarrier);
            break;
        }

        case D3D12_HEAP_TYPE_UPLOAD:
        {
            D3D12_RANGE range = { 0, 0 };
            UINT8* dataBegin = nullptr;
            hr = buffer->Map(0, &range, (void**)&dataBegin);
            if (FAILED(hr)) { OutputDebugString(L"CreateCommittedResource(): CreateCommittedResource() Failed\n"); return hr; }
            memcpy(dataBegin, pData, dataSize);
            buffer->Unmap(0, NULL);
            break;
        }

        case D3D12_HEAP_TYPE_READBACK:
        {
            break;
        }
        default:
            break;
        }
    }

	return S_OK;
}

//-----------------------------------------------
// 
// DescHeapAllocator
// 
//-----------------------------------------------
CDescHeapAllocator::CDescHeapAllocator()
{
    m_nSlots = config::MAX_CBVSRVUAV_SLOTS + config::FRAME_CONSTANT_SLOTS;
    m_nNextIndex = 0;
    m_nDescHeapIncrementSize = 0;
}

HRESULT CDescHeapAllocator::CreateDescHeap(const ComPtr<ID3D12Device>& cpDevice)
{
    D3D12_DESCRIPTOR_HEAP_DESC heapDesc;
    heapDesc.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV;
    heapDesc.NumDescriptors = m_nSlots;
    heapDesc.Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE;
    heapDesc.NodeMask = 0;

    HRESULT hr = cpDevice->CreateDescriptorHeap(&heapDesc, IID_PPV_ARGS(m_cpHeap.GetAddressOf()));
    if (FAILED(hr)) return hr;

    m_nDescHeapIncrementSize = cpDevice->GetDescriptorHandleIncrementSize(
        D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV);

    return S_OK;
}

HRESULT CDescHeapAllocator::AllocateHeapSlot(DescHeapInfo& descHeapInfo)
{
    DescHeapInfo info;

    info.cpuHandle = m_cpHeap->GetCPUDescriptorHandleForHeapStart();
    info.gpuHandle = m_cpHeap->GetGPUDescriptorHandleForHeapStart();

    if (m_nNextIndex == m_nSlots)
    {
        OutputDebugString(L"CDescHeapAllocator::AllocateHeapSlot() out of range\n");
        return E_FAIL;
    }

    info.cpuHandle.ptr += m_nDescHeapIncrementSize * m_nNextIndex;
    info.gpuHandle.ptr += m_nDescHeapIncrementSize * m_nNextIndex;
    info.index = m_nNextIndex++;

    descHeapInfo = info;

    return S_OK;
}

// -------------------------------------------
//
// FrameConstants
//
// -------------------------------------------
//-----------------------------------
//[아래 코드는 AI로 구현됨]
HRESULT CFrameConstants::Create(const GraphicsResources& graphics)
{
	const UINT stride = D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT;
	HRESULT hr = CreateBufferResource(graphics.device, graphics.commandList, m_cpUploadBuffer,
		nullptr, static_cast<size_t>(stride) * config::FRAME_CONSTANT_SLOTS);
	if (FAILED(hr)) return hr;

	const D3D12_RANGE readRange{ 0, 0 };
	hr = m_cpUploadBuffer->Map(0, &readRange, reinterpret_cast<void**>(&m_mapped));
	if (FAILED(hr)) return hr;

	m_slots.resize(config::FRAME_CONSTANT_SLOTS);
	D3D12_CONSTANT_BUFFER_VIEW_DESC view{};
	view.SizeInBytes = stride;
	view.BufferLocation = m_cpUploadBuffer->GetGPUVirtualAddress();

	for (DescHeapInfo& slot : m_slots)
	{
		hr = graphics.descriptors.AllocateHeapSlot(slot);
		if (FAILED(hr)) return hr;

		graphics.device->CreateConstantBufferView(&view, slot.cpuHandle);
		view.BufferLocation += stride;
	}

	m_cpCommandList = graphics.commandList;
	return S_OK;
}

void CFrameConstants::Release()
{
	if (m_mapped) m_cpUploadBuffer->Unmap(0, nullptr);

	m_mapped = nullptr;
	m_cpUploadBuffer.Reset();
	m_cpCommandList.Reset();

	m_slots.clear();
	m_nextSlot = 0;
}
//-----------------------------------
