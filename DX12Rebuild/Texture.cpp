#include "pch.h"
#include "Texture.h"

//=========================================================================================
//=========================================================================================
CTexture::CTexture()
{
}

HRESULT CTexture::CreateTexture(
	const GraphicsResources& graphics,
	const wchar_t* fileName,
	bool isWIC
)
{
	auto& cpDevice = graphics.device;
	auto& cpCommandList = graphics.commandList;
	auto& allocator = graphics.descriptors;

	std::unique_ptr<uint8_t[]> pixelData;
	std::vector<D3D12_SUBRESOURCE_DATA> subData;
	DDS_ALPHA_MODE ddsAlpha = DDS_ALPHA_MODE_UNKNOWN;
	bool bIsCubeMap = false;

	//m_cpBuffer에 디폴트 텍스처 리소스 생성
	//DDS 이미지 데이터를 GPU에 복사한 상태는 아님
	HRESULT hr;
	if (isWIC)
	{
		//dds 아닌 파일은 밉맵 없음
		subData.resize(1);
		hr = LoadWICTextureFromFileEx(
			cpDevice.Get(),
			fileName,
			0,
			D3D12_RESOURCE_FLAG_NONE,
			DDS_LOADER_DEFAULT,
			m_cpBuffer.GetAddressOf(),
			pixelData,
			subData[0]
		);
		if (FAILED(hr)) return hr;
	}
	else
	{
		hr = LoadDDSTextureFromFileEx(
			cpDevice.Get(),
			fileName,
			0,
			D3D12_RESOURCE_FLAG_NONE,
			DDS_LOADER_DEFAULT,
			m_cpBuffer.GetAddressOf(),
			pixelData,
			subData,
			&ddsAlpha,
			&bIsCubeMap
		);
		if (FAILED(hr)) return hr;
	}

	if (subData.empty()) return E_FAIL;

	//GPU 복사용 배치를 고려한 UPLOAD 버퍼 크기 계산
	//밉맵, 압축 등 요소 때문에 API 사용하여 정확히 계산
	UINT64 reqSize = GetRequiredIntermediateSize(m_cpBuffer.Get(), 0, subData.size());

	//UPLOAD BUFFER
	hr = CreateBufferResource(
		cpDevice,
		cpCommandList,
		m_cpUploadBuffer,
		nullptr,
		reqSize,
		D3D12_HEAP_TYPE_UPLOAD,
		D3D12_RESOURCE_STATE_GENERIC_READ);
	if (FAILED(hr)) return hr;

	//텍스처 COMMON->COPY_DEST 전환
	D3D12_RESOURCE_BARRIER resBarrier;
	resBarrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
	resBarrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
	resBarrier.Transition.pResource = m_cpBuffer.Get();
	resBarrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
	resBarrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COMMON;
	resBarrier.Transition.StateAfter = D3D12_RESOURCE_STATE_COPY_DEST;
	//-----------------------------------
	//[아래 코드는 AI로 구현됨]
	// WIC 로더는 이미 COPY_DEST 상태로 리소스를 생성한다.
	if (!isWIC) cpCommandList->ResourceBarrier(1, &resBarrier);
	//-----------------------------------

	//CPU데이터를 UPLOAD 버퍼에 배치 -> 텍스처 복사 명령 기록
	UINT64 result = UpdateSubresources(
		cpCommandList.Get(),
		m_cpBuffer.Get(),
		m_cpUploadBuffer.Get(),
		0,
		0,
		subData.size(),
		subData.data());
	if (result == 0) return E_FAIL;

	//텍스처 COPY_DEST->PIXEL_SHADER_RESOURCE 전환
	resBarrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
	resBarrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
	cpCommandList->ResourceBarrier(1, &resBarrier);

	//SRV 디스크립터 힙 공간 할당받기
	hr = allocator.AllocateHeapSlot(m_SRVDescHeapInfo);
	if (FAILED(hr)) return hr;

	cpDevice->CreateShaderResourceView(m_cpBuffer.Get(), nullptr, m_SRVDescHeapInfo.cpuHandle);

	return S_OK;
}

HRESULT CTexture::CreateTextureArray(
	const GraphicsResources& graphics,
	const int size,
	const std::vector<std::wstring>& fileNames,
	bool isWIC
)
{
	if (size <= 0) return E_INVALIDARG;
	auto& cpDevice = graphics.device;
	auto& cpCommandList = graphics.commandList;
	auto& allocator = graphics.descriptors;

	std::vector<std::unique_ptr<uint8_t[]>> pixelData;
	std::vector<D3D12_SUBRESOURCE_DATA> tempSubData;
	std::vector<D3D12_SUBRESOURCE_DATA> allSubresData;
	std::vector<D3D12_RESOURCE_DESC> tempResDesc;
	DDS_ALPHA_MODE ddsAlpha = DDS_ALPHA_MODE_UNKNOWN;
	bool bIsCubeMap = false;

	pixelData.resize(size);
	allSubresData.reserve(size);
	tempResDesc.resize(size);

	ComPtr<ID3D12Resource> tempTex;

	//m_cpBuffer에 디폴트 텍스처 리소스 생성
	//DDS 이미지 데이터를 GPU에 복사한 상태는 아님
	HRESULT hr;
	if (isWIC)
	{
		for (int i = 0; i < size; ++i)
		{
			//dds 아닌 파일은 밉맵 없음
			tempSubData.resize(1);
			hr = LoadWICTextureFromFileEx(
				cpDevice.Get(),
				fileNames[i].c_str(),
				0,
				D3D12_RESOURCE_FLAG_NONE,
				DDS_LOADER_DEFAULT,
				tempTex.ReleaseAndGetAddressOf(),
				pixelData[i],
				tempSubData[0]
			);
			if (FAILED(hr)) return hr;
			tempResDesc[i] = tempTex->GetDesc();
			allSubresData.insert(allSubresData.end(), tempSubData.begin(), tempSubData.end());
			tempSubData.clear();
		}
	}
	else
	{
		for (int i = 0; i < size; ++i)
		{
			hr = LoadDDSTextureFromFileEx(
				cpDevice.Get(),
				fileNames[i].c_str(),
				0,
				D3D12_RESOURCE_FLAG_NONE,
				DDS_LOADER_DEFAULT,
				tempTex.ReleaseAndGetAddressOf(),
				pixelData[i],
				tempSubData,
				&ddsAlpha,
				&bIsCubeMap
			);
			if (FAILED(hr)) return hr;
			tempResDesc[i] = tempTex->GetDesc();
			allSubresData.insert(allSubresData.end(), tempSubData.begin(), tempSubData.end());
			tempSubData.clear();
		}
	}

	if (allSubresData.empty()) return E_FAIL;

	D3D12_RESOURCE_DESC repDesc = tempResDesc[0];
	for (int i = 0; i < size; ++i)
	{
		auto& desc = tempResDesc[i];
		if (desc.Width != repDesc.Width ||
			desc.Height != repDesc.Height ||
			desc.Format != repDesc.Format ||
			desc.MipLevels != repDesc.MipLevels)
		{
			std::wstring out = 
				L"CTexture::CreateTextureArray() texture "
				+ std::to_wstring(i)
				+ L" does not fits\n";
			OutputDebugString(out.data());
			return E_FAIL;
		}
	}

	//크기 지정
	repDesc.DepthOrArraySize = size;

	//Load*TextureFromFile은 파일 1개 크기의 리소스만 만들어줌. 개별 버퍼 생성 필수
	hr = CreateBufferResource(
		cpDevice,
		cpCommandList,
		m_cpBuffer,
		nullptr,
		0,
		D3D12_HEAP_TYPE_DEFAULT,
		D3D12_RESOURCE_STATE_COPY_DEST,
		nullptr,
		&repDesc
	);
	if (FAILED(hr)) return hr;

	//GPU 복사용 배치를 고려한 UPLOAD 버퍼 크기 계산
	//밉맵, 압축 등 요소 때문에 API 사용하여 정확히 계산
	UINT64 reqSize = GetRequiredIntermediateSize(m_cpBuffer.Get(), 0, allSubresData.size());

	//UPLOAD BUFFER
	hr = CreateBufferResource(
		cpDevice,
		cpCommandList,
		m_cpUploadBuffer,
		nullptr,
		reqSize,
		D3D12_HEAP_TYPE_UPLOAD,
		D3D12_RESOURCE_STATE_GENERIC_READ);
	if (FAILED(hr)) return hr;

	//CPU데이터를 UPLOAD 버퍼에 배치 -> 텍스처 복사 명령 기록
	UINT64 result = UpdateSubresources(
		cpCommandList.Get(),
		m_cpBuffer.Get(),
		m_cpUploadBuffer.Get(),
		0,
		0,
		allSubresData.size(),
		allSubresData.data());
	if (result == 0) return E_FAIL;

	//텍스처 COPY_DEST->PIXEL_SHADER_RESOURCE 전환
	D3D12_RESOURCE_BARRIER resBarrier;
	resBarrier.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION;
	resBarrier.Flags = D3D12_RESOURCE_BARRIER_FLAG_NONE;
	resBarrier.Transition.pResource = m_cpBuffer.Get();
	resBarrier.Transition.Subresource = D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES;
	resBarrier.Transition.StateBefore = D3D12_RESOURCE_STATE_COPY_DEST;
	resBarrier.Transition.StateAfter = D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE;
	cpCommandList->ResourceBarrier(1, &resBarrier);

	//SRV 디스크립터 힙 공간 할당받기
	hr = allocator.AllocateHeapSlot(m_SRVDescHeapInfo);
	if (FAILED(hr)) return hr;

	D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc;
	srvDesc.Format = repDesc.Format;
	srvDesc.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2DARRAY;
	srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
	srvDesc.Texture2DArray.MostDetailedMip = 0;
	srvDesc.Texture2DArray.MipLevels = repDesc.MipLevels;
	srvDesc.Texture2DArray.FirstArraySlice = 0;
	srvDesc.Texture2DArray.ArraySize = repDesc.DepthOrArraySize;
	srvDesc.Texture2DArray.PlaneSlice = 0;
	srvDesc.Texture2DArray.ResourceMinLODClamp = 0.0f;
	cpDevice->CreateShaderResourceView(m_cpBuffer.Get(), &srvDesc, m_SRVDescHeapInfo.cpuHandle);

	return S_OK;
}

void CTexture::ReleaseUploadBuffer()
{
	m_cpUploadBuffer.Reset();
}

//----------------------------------------------
//
// HeightMapImage
// 
//----------------------------------------------
CHeightMapImage::CHeightMapImage(LPCTSTR pFileName, int nWidth, int nLength)
	:
	m_nWidth(nWidth),
	m_nLength(nLength)
{
	std::ifstream file{ pFileName, std::ios::binary };
	if (!file)
	{
		OutputDebugString(L"CHeightMapImage::CHeightMapImage() Failed to open file\n");
		return;
	}
	BYTE* pHeightMapPixels = new BYTE[m_nWidth * m_nLength];

	if (file.read(reinterpret_cast<char*>(pHeightMapPixels), m_nWidth * m_nLength))
	{
		m_pHeightMapPixels.resize(m_nWidth * m_nLength);
		for (int z = 0; z < m_nLength; ++z)
		{
			for (int x = 0; x < m_nWidth; ++x)
			{
				//픽셀 좌표계(좌상단 원점)를 지형 좌표계로 변형(좌하단 원점)
				m_pHeightMapPixels[x + ((m_nLength - 1 - z) * m_nWidth)] = pHeightMapPixels[x + (z * m_nWidth)];
			}
		}
	}

	if (pHeightMapPixels) delete[] pHeightMapPixels;
}

CHeightMapImage::~CHeightMapImage()
{
}

float CHeightMapImage::GetHeight(float fx, float fz)
{
	if (m_pHeightMapPixels.empty() || m_nWidth < 2 || m_nLength < 2)
		return 0.0f;

	//지형 범위 벗어남
	if (fx < 0.0f || fz < 0.0f || fx >= m_nWidth || fz >= m_nLength)
		return 0.0f;

	int x = (int)fx, z = (int)fz;
	if (x == m_nWidth - 1) x = m_nWidth - 2;
	if (z == m_nLength - 1) z = m_nLength - 2;

	float fxPercent = fx - x, fzPercent = fz - z;
	
	float fBottomLeft = (float)m_pHeightMapPixels[x + (z * m_nWidth)];
	float fBottomRight = (float)m_pHeightMapPixels[(x + 1) + (z * m_nWidth)];
	float fTopLeft = (float)m_pHeightMapPixels[x + ((z + 1) * m_nWidth)];
	float fTopRight = (float)m_pHeightMapPixels[(x + 1) + ((z + 1) * m_nWidth)];

	float fTopHeight = fTopLeft * (1 - fxPercent) + fTopRight * fxPercent;
	float fBottomHeight = fBottomLeft * (1 - fxPercent) + fBottomRight * fxPercent;
	float fHeight = fBottomHeight * (1 - fzPercent) + fTopHeight * fzPercent;

	return fHeight;
}
