#include "pch.h"
#include "ParticleSystem.h"
#include "Shader.h"

CParticleSystem::CParticleSystem(std::shared_ptr<CGraphicsShader>& spShader)
	: m_spShader(spShader)
{}

CParticleSystem::~CParticleSystem()
{
	D3D12_RANGE range{ 0, 0 };
	if (m_cpSpawnBuffer) m_cpSpawnBuffer->Unmap(0, &range);
}

void CParticleSystem::Init(const GraphicsResources& graphics)
{
	for (int i = 0; i < 2; ++i)
	{
		CreateBufferResource(
			graphics.device,
			graphics.commandList,
			m_cpParticleBuffers[i],
			nullptr,
			sizeof(ParticleVertex) * config::stage::MaxParticles,
			D3D12_HEAP_TYPE_DEFAULT
		);
		m_particleBufferViews[i].BufferLocation = m_cpParticleBuffers[i]->GetGPUVirtualAddress();
		m_particleBufferViews[i].SizeInBytes = sizeof(ParticleVertex) * config::stage::MaxParticles;
		m_particleBufferViews[i].StrideInBytes = sizeof(ParticleVertex);
	}

	CreateBufferResource(
		graphics.device,
		graphics.commandList,
		m_cpFilledSizeBuffer,
		nullptr,
		sizeof(UINT64),
		D3D12_HEAP_TYPE_DEFAULT,
		D3D12_RESOURCE_STATE_STREAM_OUT
	);

	UINT64 zero = 0;
	CreateBufferResource(
		graphics.device,
		graphics.commandList,
		m_cpZeroUploadBuffer,
		&zero,
		sizeof(UINT64)
	);

	CreateBufferResource(
		graphics.device,
		graphics.commandList,
		m_cpReadbackBuffer,
		nullptr,
		sizeof(UINT64),
		D3D12_HEAP_TYPE_READBACK
	);

	CreateBufferResource(
		graphics.device,
		graphics.commandList,
		m_cpSpawnBuffer,
		nullptr,
		sizeof(ParticleVertex) * config::stage::MaxEmitterSpawnPerFrame
	);

	m_spawnBufferView.BufferLocation = m_cpSpawnBuffer->GetGPUVirtualAddress();
	m_spawnBufferView.SizeInBytes = sizeof(ParticleVertex) * config::stage::MaxEmitterSpawnPerFrame;
	m_spawnBufferView.StrideInBytes = sizeof(ParticleVertex);

	D3D12_RANGE range{ 0, 0 };
	m_cpSpawnBuffer->Map(0, &range, (void**)&m_pMappedSpawn);
}

void CParticleSystem::AddEmitter(const ParticleVertex& newEmitter)
{
	m_vPendingSpawns.push_back(newEmitter);
}

//-----------------------------------
//[아래 코드는 AI로 구현됨]
void CParticleSystem::ResetCount()
{
	m_vPendingSpawns.clear();
	m_nActiveParticles = 0;
	m_bHasReadback = false;
}
//-----------------------------------

void CParticleSystem::SyncFromPreviousFrame(ComPtr<ID3D12GraphicsCommandList>& cpCommandList)
{
	if (m_bHasReadback)
	{
		D3D12_RANGE readRange{ 0, sizeof(UINT64) };
		m_cpReadbackBuffer->Map(0, &readRange, (void**)&m_pMappedReadback);
		UINT64 filledBytes = *m_pMappedReadback;
		m_cpReadbackBuffer->Unmap(0, &readRange);
		UINT count = static_cast<UINT>(filledBytes / sizeof(ParticleVertex));
		m_nActiveParticles = (std::min)(count, config::stage::MaxParticles);
		std::swap(m_nSrcIndex, m_nDstIndex);
		m_bHasReadback = false;
	}
}

void CParticleSystem::DrawParticles(ComPtr<ID3D12GraphicsCommandList>& cpCommandList)
{
	//이전 프레임에서 계산한 파티클 정보 사용
	SyncFromPreviousFrame(cpCommandList);;

	if (m_nActiveParticles > 0)
	{
		m_spShader->SetGraphicsPipeline(cpCommandList, ERenderState::ParticleRender);
		cpCommandList->IASetPrimitiveTopology(D3D10_PRIMITIVE_TOPOLOGY_POINTLIST);
		cpCommandList->IASetVertexBuffers(0, 1, &m_particleBufferViews[m_nSrcIndex]);
		cpCommandList->DrawInstanced(m_nActiveParticles, 1, 0, 0);
	}

	//다음 프레임을 위한 파티클 정보 준비
	m_spShader->SetGraphicsPipeline(cpCommandList, ERenderState::ParticleSO);
	UpdateSO(cpCommandList);
}

void CParticleSystem::UpdateSO(ComPtr<ID3D12GraphicsCommandList>& cpCommandList)
{
	if (m_nActiveParticles == 0 && m_vPendingSpawns.empty()) return;

	//FilledSize 0으로 리셋 후 dst버퍼를 STREAM_OUT으로 전환
	D3D12_RESOURCE_BARRIER barriers[2] =
	{
		MakeTransitionBarrier(m_cpFilledSizeBuffer,
			D3D12_RESOURCE_STATE_STREAM_OUT, D3D12_RESOURCE_STATE_COPY_DEST),
		MakeTransitionBarrier(m_cpParticleBuffers[m_nDstIndex],
			D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER, D3D12_RESOURCE_STATE_STREAM_OUT)
	};
	cpCommandList->ResourceBarrier(2, barriers);
	
	cpCommandList->CopyBufferRegion(
		m_cpFilledSizeBuffer.Get(), 0,
		m_cpZeroUploadBuffer.Get(), 0,
		sizeof(UINT64));

	barriers[0] = MakeTransitionBarrier(m_cpFilledSizeBuffer,
		D3D12_RESOURCE_STATE_COPY_DEST, D3D12_RESOURCE_STATE_STREAM_OUT);
	cpCommandList->ResourceBarrier(1, barriers);

	//SO 타겟 지정
	D3D12_STREAM_OUTPUT_BUFFER_VIEW SOView{};
	SOView.BufferLocation = m_cpParticleBuffers[m_nDstIndex]->GetGPUVirtualAddress();
	SOView.SizeInBytes = sizeof(ParticleVertex) * config::stage::MaxParticles;
	SOView.BufferFilledSizeLocation = m_cpFilledSizeBuffer->GetGPUVirtualAddress();
	cpCommandList->SOSetTargets(0, 1, &SOView);
	cpCommandList->IASetPrimitiveTopology(D3D_PRIMITIVE_TOPOLOGY_POINTLIST);

	//기존 살아있는 파티클 갱신
	if (m_nActiveParticles > 0)
	{
		cpCommandList->IASetVertexBuffers(0, 1, &m_particleBufferViews[m_nSrcIndex]);
		cpCommandList->DrawInstanced(m_nActiveParticles, 1, 0, 0);
	}

	//이번 프레임의 새 Emitter 스폰
	if (!m_vPendingSpawns.empty())
	{
		UINT spawnCount = (std::min)(static_cast<UINT>(m_vPendingSpawns.size()),
			config::stage::MaxEmitterSpawnPerFrame);
		::memcpy(m_pMappedSpawn, m_vPendingSpawns.data(), sizeof(ParticleVertex) * spawnCount);
		cpCommandList->IASetVertexBuffers(0, 1, &m_spawnBufferView);
		cpCommandList->DrawInstanced(spawnCount, 1, 0, 0);
		m_vPendingSpawns.clear();
	}

	//SO 해제 후 FilledSize Readback 복사 후 상태 전환
	cpCommandList->SOSetTargets(0, 0, nullptr);

	barriers[0] = MakeTransitionBarrier(m_cpFilledSizeBuffer,
		D3D12_RESOURCE_STATE_STREAM_OUT, D3D12_RESOURCE_STATE_COPY_SOURCE);
	barriers[1] = MakeTransitionBarrier(m_cpParticleBuffers[m_nDstIndex],
		D3D12_RESOURCE_STATE_STREAM_OUT, D3D12_RESOURCE_STATE_VERTEX_AND_CONSTANT_BUFFER);
	cpCommandList->ResourceBarrier(2, barriers);

	cpCommandList->CopyBufferRegion(
		m_cpReadbackBuffer.Get(), 0,
		m_cpFilledSizeBuffer.Get(), 0,
		sizeof(UINT64));

	barriers[0] = MakeTransitionBarrier(m_cpFilledSizeBuffer,
		D3D12_RESOURCE_STATE_COPY_SOURCE, D3D12_RESOURCE_STATE_STREAM_OUT);
	cpCommandList->ResourceBarrier(1, barriers);

	m_bHasReadback = true;
}
