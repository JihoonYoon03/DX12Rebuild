#pragma once

#include "Mesh.h"

class CGraphicsShader;

// -------------------------------------------
//
// ParticleSystem
//
// -------------------------------------------
class CParticleSystem
{
public:
	CParticleSystem(std::shared_ptr<CGraphicsShader>& spShader);
	~CParticleSystem();

	void Init(const GraphicsResources& graphics);

	void AddEmitter(const ParticleVertex& newEmitter);
	//-----------------------------------
	//[아래 코드는 AI로 구현됨]
	void ResetCount();
	//-----------------------------------

	void SyncFromPreviousFrame(ComPtr<ID3D12GraphicsCommandList>& cpCommandList);
	void DrawParticles(ComPtr<ID3D12GraphicsCommandList>& cpCommandList);
	void UpdateSO(ComPtr<ID3D12GraphicsCommandList>& cpCommandList);

private:
	std::shared_ptr<CGraphicsShader>	m_spShader;

	//파티클 정보를 담는 버퍼
	ComPtr<ID3D12Resource>		m_cpParticleBuffers[2];
	D3D12_VERTEX_BUFFER_VIEW	m_particleBufferViews[2]{};
	UINT						m_nSrcIndex = 0;
	UINT						m_nDstIndex = 1;

	//GPU가 기록한 바이트 수 버퍼
	ComPtr<ID3D12Resource>		m_cpFilledSizeBuffer;

	//FilledSize를 0으로 밀기 위한 버퍼
	ComPtr<ID3D12Resource>		m_cpZeroUploadBuffer;

	//CPU로 카운트 읽어올 버퍼
	ComPtr<ID3D12Resource>		m_cpReadbackBuffer;
	UINT64*						m_pMappedReadback = nullptr;

	//이번 프레임에 스폰할 Emitter용 버퍼
	ComPtr<ID3D12Resource>		m_cpSpawnBuffer;
	D3D12_VERTEX_BUFFER_VIEW	m_spawnBufferView{};
	UINT8*						m_pMappedSpawn = nullptr;

	std::vector<ParticleVertex>	m_vPendingSpawns;
	UINT						m_nActiveParticles = 0;
	bool						m_bHasReadback = false;
};
