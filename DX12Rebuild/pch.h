// header.h: 표준 시스템 포함 파일
// 또는 프로젝트 특정 포함 파일이 들어 있는 포함 파일입니다.
//

#pragma once

#include "targetver.h"
#define WIN32_LEAN_AND_MEAN             // 거의 사용되지 않는 내용을 Windows 헤더에서 제외합니다.
// Windows 헤더 파일
#include <windows.h>
// C 런타임 헤더 파일입니다.
#include <stdlib.h>
#include <malloc.h>
#include <memory.h>
#include <tchar.h>

#include <string>
#include <vector>
#include <iterator>
#include <memory>
#include <optional>
#include <fstream>
#include <sstream>
#include <unordered_map>
#include <functional>
#include <ranges>
#include <random>
//-----------------------------------
//[아래 코드는 AI로 구현됨]
#include <algorithm>
#include <cmath>
//-----------------------------------

#include <wrl.h>
#include <shellapi.h>

#include <d3d12.h>
#include <dxgi1_4.h>
#include <d3dcompiler.h>
#include <dxgidebug.h>

#pragma comment(lib, "d3d12.lib")
#pragma comment(lib, "dxgi.lib")
#pragma comment(lib, "d3dcompiler.lib")
#pragma comment(lib, "dxguid.lib")

#include <DirectXMath.h>
#include <DirectXPackedVector.h>
#include <DirectXColors.h>
#include <DirectXCollision.h>

#include "d3dx12.h"
#include "DDSTextureLoader12.h"
#include "WICTextureLoader12.h"
#include "Config.h"

//1Byte
#define DIR_FORWARD		0x01
#define DIR_BACKWARD	0x02
#define DIR_LEFT		0x04
#define DIR_RIGHT		0x08
#define DIR_UP			0x10
#define DIR_DOWN		0x20
#define TURRET_LEFT		0x40
#define TURRET_RIGHT	0x80

//2Bytes
#define CANNON_UP		0x100
#define CANNON_DOWN		0x200


using namespace DirectX;
using namespace DirectX::PackedVector;
using Microsoft::WRL::ComPtr;

//256 배수로 크기 리턴
template<class T>
inline constexpr UINT GetTypeSize256() { return (sizeof(T) + 255) & ~255; }

D3D12_RESOURCE_BARRIER MakeTransitionBarrier(
	ComPtr<ID3D12Resource>& resource,
	D3D12_RESOURCE_STATES before,
	D3D12_RESOURCE_STATES after);

HRESULT CreateBufferResource(
	const ComPtr<ID3D12Device>& cpDevice,
	const ComPtr<ID3D12GraphicsCommandList>& cpCommandList,
	ComPtr<ID3D12Resource>& buffer,
	const void* pData,
	size_t dataSize,
	D3D12_HEAP_TYPE heapType = D3D12_HEAP_TYPE_UPLOAD,
	D3D12_RESOURCE_STATES d3dResourceStates = D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER,
	ComPtr<ID3D12Resource>* pUploadBuffer = nullptr,
	D3D12_RESOURCE_DESC* resourceDesc = nullptr,
	D3D12_CLEAR_VALUE* clearValue = nullptr
);


struct DescHeapInfo
{
	D3D12_CPU_DESCRIPTOR_HANDLE cpuHandle;
	D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle;
	UINT						index;
};

class CDescHeapAllocator
{
public:
	CDescHeapAllocator();
	HRESULT CreateDescHeap(const ComPtr<ID3D12Device>& cpDevice);

	HRESULT AllocateHeapSlot(DescHeapInfo& srvDescHeapInfo);

	ID3D12DescriptorHeap* const* GetDescriptorHeap() { return m_cpHeap.GetAddressOf(); }

private:
	ComPtr<ID3D12DescriptorHeap>	m_cpHeap;
	UINT							m_nSlots;
	UINT							m_nNextIndex;
	UINT							m_nDescHeapIncrementSize;

};

//-----------------------------------
//[아래 코드는 AI로 구현됨]
struct GraphicsResources
{
	const ComPtr<ID3D12Device>& device;
	const ComPtr<ID3D12GraphicsCommandList>& commandList;
	CDescHeapAllocator& descriptors;
};

class CFrameConstants
{
public:
	HRESULT Create(const GraphicsResources& graphics);
	void Release();
	void BeginFrame() { m_nextSlot = 0; }
	ComPtr<ID3D12GraphicsCommandList>& GetCommandList() { return m_cpCommandList; }

	template<class T>
	bool Bind(UINT rootParameter, const T& data)
	{
		static_assert(sizeof(T) <= D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT);
		if (m_nextSlot >= m_slots.size())
		{
			if (m_nextSlot == m_slots.size()) OutputDebugStringW(L"Frame constant storage is full.\n");
			m_nextSlot = m_slots.size() + 1;
			return false;
		}

		::memcpy(m_mapped + m_nextSlot * D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT, &data, sizeof(T));
		m_cpCommandList->SetGraphicsRootDescriptorTable(rootParameter, m_slots[m_nextSlot].gpuHandle);
		++m_nextSlot;
		return true;
	}

private:
	ComPtr<ID3D12Resource> m_cpUploadBuffer;
	ComPtr<ID3D12GraphicsCommandList> m_cpCommandList;
	std::vector<DescHeapInfo> m_slots;

	UINT8* m_mapped = nullptr;
	size_t m_nextSlot = 0;
};
//-----------------------------------

struct Transform
{
	XMFLOAT3 scale{ 1, 1, 1 };
	XMFLOAT3 rotation{ 0, 0, 0 };
	XMFLOAT3 position{ 0, 0, 0 };

	inline XMFLOAT4X4 getMatrix() const {
		XMMATRIX objWorldXM =
			XMMatrixMultiply(
				XMMatrixMultiply(
					XMMatrixScaling(scale.x, scale.y, scale.z),
					XMMatrixRotationRollPitchYaw(rotation.x, rotation.y, rotation.z)),
				XMMatrixTranslation(position.x, position.y, position.z));

		XMFLOAT4X4 objWorld;
		XMStoreFloat4x4(&objWorld, objWorldXM);

		return objWorld;
	}
};

//3차원 벡터의 연산
namespace Vector3
{
	inline XMFLOAT3 XMVectorToFloat3(XMVECTOR& xmvVector)
	{
		XMFLOAT3 xmf3Result;
		XMStoreFloat3(&xmf3Result, xmvVector);
		return(xmf3Result);
	}
	inline XMFLOAT3 ScalarProduct(XMFLOAT3& xmf3Vector, float fScalar, bool bNormalize =
		true)
	{
		XMFLOAT3 xmf3Result;
		if (bNormalize)
			XMStoreFloat3(&xmf3Result, XMVector3Normalize(XMLoadFloat3(&xmf3Vector)) *
				fScalar);
		else
			XMStoreFloat3(&xmf3Result, XMLoadFloat3(&xmf3Vector) * fScalar);
		return(xmf3Result);
	}
	inline XMFLOAT3 Add(const XMFLOAT3& xmf3Vector1, const XMFLOAT3& xmf3Vector2)
	{
		XMFLOAT3 xmf3Result;
		XMStoreFloat3(&xmf3Result, XMLoadFloat3(&xmf3Vector1) +
			XMLoadFloat3(&xmf3Vector2));
		return(xmf3Result);
	}
	inline XMFLOAT3 Add(const XMFLOAT3& xmf3Vector1, const XMFLOAT3& xmf3Vector2, float fScalar)
	{
		XMFLOAT3 xmf3Result;
		XMStoreFloat3(&xmf3Result, XMLoadFloat3(&xmf3Vector1) + (XMLoadFloat3(&xmf3Vector2) * fScalar));
		return(xmf3Result);
	}
	inline XMFLOAT3 Subtract(const XMFLOAT3& xmf3Vector1, const XMFLOAT3& xmf3Vector2)
	{
		XMFLOAT3 xmf3Result;
		XMStoreFloat3(&xmf3Result, XMLoadFloat3(&xmf3Vector1) -
			XMLoadFloat3(&xmf3Vector2));
		return(xmf3Result);
	}
	inline float DotProduct(const XMFLOAT3& xmf3Vector1, const XMFLOAT3& xmf3Vector2)
	{
		XMFLOAT3 xmf3Result;
		XMStoreFloat3(&xmf3Result, XMVector3Dot(XMLoadFloat3(&xmf3Vector1),
			XMLoadFloat3(&xmf3Vector2)));
		return(xmf3Result.x);
	}
	inline XMFLOAT3 CrossProduct(XMFLOAT3& xmf3Vector1, XMFLOAT3& xmf3Vector2, bool
		bNormalize = true)
	{
		XMFLOAT3 xmf3Result;
		if (bNormalize)
			XMStoreFloat3(&xmf3Result,
				XMVector3Normalize(XMVector3Cross(XMLoadFloat3(&xmf3Vector1),
					XMLoadFloat3(&xmf3Vector2))));
		else
			XMStoreFloat3(&xmf3Result, XMVector3Cross(XMLoadFloat3(&xmf3Vector1),
				XMLoadFloat3(&xmf3Vector2)));
		return(xmf3Result);
	}
	inline XMFLOAT3 Normalize(const XMFLOAT3& xmf3Vector)
	{
		XMFLOAT3 m_xmf3Normal;
		XMStoreFloat3(&m_xmf3Normal, XMVector3Normalize(XMLoadFloat3(&xmf3Vector)));
		return(m_xmf3Normal);
	}
	inline float Length(const XMFLOAT3& xmf3Vector)
	{
		XMFLOAT3 xmf3Result;
		XMStoreFloat3(&xmf3Result, XMVector3Length(XMLoadFloat3(&xmf3Vector)));
		return(xmf3Result.x);
	}
	inline float Angle(const XMVECTOR& xmvVector1, const XMVECTOR& xmvVector2)
	{
		XMVECTOR xmvAngle = XMVector3AngleBetweenNormals(xmvVector1, xmvVector2);
		return(XMConvertToDegrees(acosf(XMVectorGetX(xmvAngle))));
	}
	inline float Angle(XMFLOAT3& xmf3Vector1, XMFLOAT3& xmf3Vector2)
	{
		return(Angle(XMLoadFloat3(&xmf3Vector1), XMLoadFloat3(&xmf3Vector2)));
	}
	inline XMFLOAT3 TransformNormal(XMFLOAT3& xmf3Vector, XMMATRIX& xmmtxTransform)
	{
		XMFLOAT3 xmf3Result;
		XMStoreFloat3(&xmf3Result, XMVector3TransformNormal(XMLoadFloat3(&xmf3Vector),
			xmmtxTransform));
		return(xmf3Result);
	}
	inline XMFLOAT3 TransformCoord(const XMFLOAT3& xmf3Vector, const XMMATRIX& xmmtxTransform)
	{
		XMFLOAT3 xmf3Result;
		XMStoreFloat3(&xmf3Result, XMVector3TransformCoord(XMLoadFloat3(&xmf3Vector),
			xmmtxTransform));
		return(xmf3Result);
	}
	inline XMFLOAT3 TransformCoord(const XMFLOAT3& xmf3Vector, const XMFLOAT4X4& xmmtx4x4Matrix)
	{
		return(TransformCoord(xmf3Vector, XMLoadFloat4x4(&xmmtx4x4Matrix)));
	}
	inline XMFLOAT3 Multiply(float fScalar, const XMFLOAT3& xmf3Vector)
	{
		XMFLOAT3 xmf3Result;
		XMStoreFloat3(&xmf3Result, fScalar * XMLoadFloat3(&xmf3Vector));
		return(xmf3Result);
	}
	inline XMFLOAT3 DirectionVector(XMFLOAT3& xmf3Dest, XMFLOAT3& xmf3From)
	{
		XMFLOAT3 xmf3Result = Subtract(xmf3Dest, xmf3From);
		xmf3Result = Normalize(xmf3Result);
		return xmf3Result;
	}
}
//4차원 벡터의 연산
namespace Vector4
{
	inline XMFLOAT4 Add(XMFLOAT4& xmf4Vector1, XMFLOAT4& xmf4Vector2)
	{
		XMFLOAT4 xmf4Result;
		XMStoreFloat4(&xmf4Result, XMLoadFloat4(&xmf4Vector1) +
			XMLoadFloat4(&xmf4Vector2));
		return(xmf4Result);
	}
	inline XMFLOAT4 Multiply(XMFLOAT4& xmf4Vector1, XMFLOAT4& xmf4Vector2)
	{
		XMFLOAT4 xmf4Result;
		XMStoreFloat4(&xmf4Result, XMLoadFloat4(&xmf4Vector1) *
			XMLoadFloat4(&xmf4Vector2));
		return(xmf4Result);
	}
	inline XMFLOAT4 Multiply(float fScalar, XMFLOAT4& xmf4Vector)
	{
		XMFLOAT4 xmf4Result;
		XMStoreFloat4(&xmf4Result, fScalar * XMLoadFloat4(&xmf4Vector));
		return(xmf4Result);
	}
}
//행렬의 연산
namespace Matrix4x4
{
	inline XMFLOAT4X4 XMMatrixToFloat4x4(const XMMATRIX& xmmtx)
	{
		XMFLOAT4X4 xmmtx4x4;
		XMStoreFloat4x4(&xmmtx4x4, xmmtx);
		return xmmtx4x4;
	}
	inline XMFLOAT4X4 Identity()
	{
		XMFLOAT4X4 xmmtx4x4Result;
		XMStoreFloat4x4(&xmmtx4x4Result, XMMatrixIdentity());
		return(xmmtx4x4Result);
	}
	inline XMFLOAT4X4 Multiply(const XMFLOAT4X4& xmmtx4x4Matrix1, const XMFLOAT4X4& xmmtx4x4Matrix2)
	{
		XMFLOAT4X4 xmmtx4x4Result;
		XMStoreFloat4x4(&xmmtx4x4Result, XMLoadFloat4x4(&xmmtx4x4Matrix1) *
			XMLoadFloat4x4(&xmmtx4x4Matrix2));
		return(xmmtx4x4Result);
	}
	inline XMFLOAT4X4 Multiply(const XMFLOAT4X4& xmmtx4x4Matrix1, const XMMATRIX& xmmtxMatrix2)
	{
		XMFLOAT4X4 xmmtx4x4Result;
		XMStoreFloat4x4(&xmmtx4x4Result, XMLoadFloat4x4(&xmmtx4x4Matrix1) * xmmtxMatrix2);
		return(xmmtx4x4Result);
	}
	inline XMFLOAT4X4 Multiply(const XMMATRIX& xmmtxMatrix1, const XMFLOAT4X4& xmmtx4x4Matrix2)
	{
		XMFLOAT4X4 xmmtx4x4Result;
		XMStoreFloat4x4(&xmmtx4x4Result, xmmtxMatrix1 * XMLoadFloat4x4(&xmmtx4x4Matrix2));
		return(xmmtx4x4Result);
	}
	inline XMFLOAT4X4 Inverse(const XMFLOAT4X4& xmmtx4x4Matrix)
	{
		XMFLOAT4X4 xmmtx4x4Result;
		XMStoreFloat4x4(&xmmtx4x4Result, XMMatrixInverse(NULL,
			XMLoadFloat4x4(&xmmtx4x4Matrix)));
		return(xmmtx4x4Result);
	}
	inline XMFLOAT4X4 Transpose(const XMFLOAT4X4& xmmtx4x4Matrix)
	{
		XMFLOAT4X4 xmmtx4x4Result;
		XMStoreFloat4x4(&xmmtx4x4Result,
			XMMatrixTranspose(XMLoadFloat4x4(&xmmtx4x4Matrix)));
		return(xmmtx4x4Result);
	}
	inline XMFLOAT4X4 PerspectiveFovLH(float FovAngleY, float AspectRatio, float NearZ,
		float FarZ)
	{
		XMFLOAT4X4 xmmtx4x4Result;
		XMStoreFloat4x4(&xmmtx4x4Result, XMMatrixPerspectiveFovLH(FovAngleY, AspectRatio,
			NearZ, FarZ));
		return(xmmtx4x4Result);
	}
	inline XMFLOAT4X4 LookAtLH(const XMFLOAT3& xmf3EyePosition, const XMFLOAT3& xmf3LookAtPosition,
		const XMFLOAT3& xmf3UpDirection)
	{
		XMFLOAT4X4 xmmtx4x4Result;
		XMStoreFloat4x4(&xmmtx4x4Result, XMMatrixLookAtLH(XMLoadFloat3(&xmf3EyePosition),
			XMLoadFloat3(&xmf3LookAtPosition), XMLoadFloat3(&xmf3UpDirection)));
		return(xmmtx4x4Result);
	}
}

//-----------------------------------
//[아래 코드는 AI로 구현됨]
namespace Vector3
{
	inline float LengthSquared(const XMFLOAT3& value)
	{
		return XMVectorGetX(XMVector3LengthSq(XMLoadFloat3(&value)));
	}

	inline XMFLOAT3 Lerp(const XMFLOAT3& from, const XMFLOAT3& to, float amount)
	{
		XMFLOAT3 result;
		XMStoreFloat3(&result, XMVectorLerp(XMLoadFloat3(&from), XMLoadFloat3(&to), amount));
		return result;
	}

	inline XMFLOAT3 Forward(float yaw, float elevation = 0.0f)
	{
		const float horizontal = std::cos(elevation);
		return { std::sin(yaw) * horizontal, std::sin(elevation), std::cos(yaw) * horizontal };
	}

//-----------------------------------
	inline XMFLOAT3 TransformNormal(const XMFLOAT3& normal, const XMFLOAT4X4& matrix)
	{
		XMFLOAT3 result;
		XMStoreFloat3(&result, XMVector3TransformNormal(XMLoadFloat3(&normal), XMLoadFloat4x4(&matrix)));
		return result;
	}
//-----------------------------------
//[아래 코드는 AI로 구현됨]

	inline XMFLOAT3 RotateTowards(const XMFLOAT3& direction, const XMFLOAT3& desired, float maxAngle)
	{
		const XMVECTOR from = XMLoadFloat3(&direction);
		const XMVECTOR to = XMVector3Normalize(XMLoadFloat3(&desired));
		const float dot = std::clamp(XMVectorGetX(XMVector3Dot(from, to)), -1.0f, 1.0f);
		const float angle = std::acos(dot);
		XMFLOAT3 result;
		if (angle <= maxAngle)
		{
			XMStoreFloat3(&result, to);
			return result;
		}
		XMVECTOR axis = XMVector3Cross(from, to);
		if (XMVectorGetX(XMVector3LengthSq(axis)) < 0.000001f) axis = XMVector3Orthogonal(from);
		XMStoreFloat3(&result, XMVector3Rotate(from, XMQuaternionRotationAxis(axis, maxAngle)));
		return result;
	}
}

namespace Matrix4x4
{
	inline XMFLOAT4X4 Translation(const XMFLOAT3& offset)
	{
		return XMMatrixToFloat4x4(XMMatrixTranslation(offset.x, offset.y, offset.z));
	}

	inline XMFLOAT4X4 RotationAroundAxis(const XMFLOAT3& axis, float angle, const XMFLOAT3& pivot = {})
	{
		return XMMatrixToFloat4x4(
			XMMatrixTranslation(-pivot.x, -pivot.y, -pivot.z) *
			XMMatrixRotationAxis(XMLoadFloat3(&axis), angle) *
			XMMatrixTranslation(pivot.x, pivot.y, pivot.z));
	}

	inline XMFLOAT4X4 OrthographicLH(float width, float height, float nearZ, float farZ)
	{
		return XMMatrixToFloat4x4(XMMatrixOrthographicLH(width, height, nearZ, farZ));
	}

	inline XMFLOAT4X4 OrthographicOffCenterLH(float viewLeft, float viewRight, float viewBottom, float viewTop, float nearZ, float farZ)
	{
		return XMMatrixToFloat4x4(XMMatrixOrthographicOffCenterLH(viewLeft, viewRight, viewBottom, viewTop, nearZ, farZ));
	}
}

namespace Collision
{
	inline BoundingBox TransformBox(const BoundingBox& box, const XMFLOAT4X4& matrix)
	{
		BoundingBox result;
		box.Transform(result, XMLoadFloat4x4(&matrix));
		return result;
	}

	inline BoundingOrientedBox TransformOrientedBox(const BoundingBox& box, const XMFLOAT4X4& matrix)
	{
		BoundingOrientedBox local;
		BoundingOrientedBox::CreateFromBoundingBox(local, box);
		BoundingOrientedBox result;
		local.Transform(result, XMLoadFloat4x4(&matrix));
		return result;
	}

	// 선분 시작점 내부는 즉시 명중, 선분 밖 교차 또는 미교차는 2를 반환한다.
	inline float SegmentBoxFraction(const XMFLOAT3& start, const XMFLOAT3& end, const BoundingOrientedBox& box)
	{
		const XMVECTOR origin = XMLoadFloat3(&start);
		if (box.Contains(origin) != DISJOINT) return 0.0f;
		const XMVECTOR step = XMVectorSubtract(XMLoadFloat3(&end), origin);
		const float length = XMVectorGetX(XMVector3Length(step));
		if (length <= 0.000001f) return 2.0f;
		float distance;
		if (!box.Intersects(origin, XMVectorScale(step, 1.0f / length), distance) || distance > length)
			return 2.0f;
		return distance / length;
	}

	inline BoundingOrientedBox MakeFootprint(const BoundingBox& box, const Transform& pose)
	{
		const BoundingOrientedBox local(
			{ box.Center.x, 0.0f, box.Center.z },
			{ box.Extents.x, 1.0f, box.Extents.z },
			{ 0.0f, 0.0f, 0.0f, 1.0f });
		Transform planarPose = pose;
		planarPose.position.y = 0.0f;
		planarPose.rotation.x = planarPose.rotation.z = 0.0f;
		planarPose.scale.y = 1.0f;
		const XMFLOAT4X4 matrix = planarPose.getMatrix();
		BoundingOrientedBox result;
		local.Transform(result, XMLoadFloat4x4(&matrix));
		return result;
	}

	// A result in [0, 1] gives the hit position along the segment.
	inline float SegmentSphereFraction(const XMFLOAT3& start, const XMFLOAT3& end, const XMFLOAT3& center, float radius)
	{
		const XMFLOAT3 offset = Vector3::Subtract(start, center);
		const XMFLOAT3 step = Vector3::Subtract(end, start);
		const float c = Vector3::LengthSquared(offset) - radius * radius;
		if (c <= 0.0f) return 0.0f;

		const float a = Vector3::LengthSquared(step);
		const float b = Vector3::DotProduct(step, offset);
		const float discriminant = b * b - a * c;
		if (a <= 0.000001f || b >= 0.0f || discriminant < 0.0f) return 2.0f;
		return (-b - std::sqrt(discriminant)) / a;
	}
}
//-----------------------------------