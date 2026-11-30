# DX12Rebuild 작업 인수인계 (빌보드 진행 중)

기준일: 2026-11-30 (한국 시간)  
기준 브랜치: `Assignment02`  
기준 커밋: `f5931ba` (`빌보드 작업 진행중`)

---

## 1. 협업 방식과 코드 규칙

- 사용자가 DirectX 12를 학습하며 직접 구현하고 있음. 개념/설계 질문은 원리와 현재 코드의 연결을 설명하고, 코드 수정은 사용자가 요청한 범위 안에서만 진행.
- 한국어·존댓말로 응답. 구현 질문에는 관련 파일과 함수를 함께 짚어 줄 것.
- 빌드와 실행은 사용자가 Visual Studio(`DX12Framework.sln`)에서 직접 확인함.
- `auto`는 중첩된 접근을 짧은 참조(`auto&`)로 줄이는 경우 외에는 남발하지 않음. 리소스 전달에 싱글톤/전역 변수 사용 지양(단, 현재 `GameFramework.h/.cpp`에 난수 엔진 `extern std::mt19937 dre;`가 있음).
- 오브젝트 생성·배치 코드에는 **무엇을 만드는지 한글 주석 + 빈 줄 구분**을 유지하고, 기존 작성자 표기(`//[직접 작성한 코드]`, `//[아래 코드는 AI로 구현됨]`)와 파일 인코딩/CRLF를 보존할 것.

---

## 2. 과제 2 전체 우선순위 및 현재 단계

1. **GS + 인스턴싱** — 카메라를 향하는 빌보드(잔디·꽃·나무) ← **현재 진행 중**, 이후 파티클 효과
2. **Compute Shader** — 후처리
3. **테셀레이션** — 지형 적용
4. **스텐실** — 외곽선·반사 등

---

## 3. 현재까지 구현된 내용 (커밋 `f5931ba` 기준)

- **카메라 위치 전달** (`Camera.h`, `Shader.h`, `Scene.cpp`)
  - `CCamera::GetPosition()` 추가, `CB_SceneInfo` / `cbSceneInfo`에 `cameraPos` 추가 및 `CScene::DrawScene()`에서 바인딩 완료.
- **루트 시그니처 & PSO 기반** (`Shader.h`, `Shader.cpp`)
  - `CreateRootSignature()`의 루트 파라미터를 7개로 확장해 `rootParams[6]`에 `register(t3)` SRV(PIXEL 가시성) 추가.
  - `ERenderState::Billboard` 추가, `CreateDefaultPipelineState()`에 `numElements` 인자 추가, `CreateShader()`에 `Billboard` PSO 생성 코드 초안 작성.
- **빌보드 셰이더** (`Shaders.hlsl`)
  - `Texture2DArray bushTexArray : register(t3);` 선언.
  - `VSBillboard` (`SV_InstanceID`를 `% 4`로 전달), `GSBillboard` (Y축 고정 빌보드 4정점 `TriangleStream`), `PSBillboard` 작성.
  - `Lighting()`에 뷰 벡터 정규화 및 `fSpecularHighlight > 0.0f` 가드 추가.
- **인스턴스 데이터 & 리소스** (`Mesh.h`, `Config.h`, `GameObject.h/.cpp`, `Resources/`)
  - `Mesh.h`에 `BillboardInput { XMFLOAT3 pos; XMFLOAT2 size; }` 추가.
  - `Config.h`에 잔디 인스턴스 수·크기 상수 추가.
  - `CTerrainObject`에 `m_maxHeight`/`m_minHeight` 추적, `CreatePlantsBuffer()`, `ReleaseUploadBuffer()`, `DrawObject()` 내 드로우 호출 초안 추가.
  - `Resources/`에 `Flower01.dds`, `Flower02.dds`, `Grass01.dds`, `Grass02.dds` 추가 완료.

---

## 4. 현재 남아있는 수정·구현 항목

다음 대화에서는 아래 항목들부터 순서대로 점검/보완하면 됩니다.

### A. `Config.h`
- `TerrainGrassSizeMax`, `TerrainGrassRandomMin`, `TerrainGrassRandomMax`가 `int`로 선언되어 소수점이 잘림 → `float`로 수정 필요.

### B. `Shader.cpp` (`Billboard` PSO)
- `CompileShaderFromFile(..., "GSBillboard", "gs_5_0")`가 `cpGS`가 아니라 `cpVS`에 컴파일하고 있음.
- `billboardPsoDesc.VS`/`GS`의 `BytecodeLength` 및 `pShaderBytecode`에 `cpPS`/`cpVS`가 잘못 대입되어 있음.
- `D3D12_INPUT_CLASSIFICATION_PER_INSTANCE_DATA`의 `InstanceDataStepRate`가 `0` → `1`로 수정 필요.
- `billboardPsoDesc.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_POINT;` 미지정 (현재 기본 `TRIANGLE`).
- *(권장)* `RasterizerState.CullMode = D3D12_CULL_MODE_NONE;` 고려.

### C. `Shaders.hlsl`
- `VSBillboard`: `output.size = input.size;` 누락 (`output.pos`에는 `.xyz` 명시 권장).
- `GSBillboard`: `output.wpos = input[0].pos;` → 각 꼭짓점의 월드 좌표인 `positions[i].xyz`로 수정 필요.
- `PSBillboard`: `bushTexArray.Sample(...)` 직후 `clip(tex.a - 0.1f);` 알파 컷아웃 누락.
- `Lighting()`: `lightColor`, `ambient`, `specular`의 `float3`/`float4` 혼용 정리 및 원래 `albedoColor.a` 유지.

### D. `GameObject.h` / `GameObject.cpp`
- `m_nPlantsCreated = 0;` 초기화 누락 및 `CreatePlantsBuffer()` 호출처 누락.
- `CreatePlantsBuffer()` 버퍼 크기가 `sizeof(BillboardInput) * TerrainGrassInstanceMax`가 아니라 `TerrainGrassInstanceMax` 바이트로 잡혀 있음.
- `D3D12_HEAP_TYPE_DEFAULT` 리소스를 `Map()`하려 하고 있으며, `ReleaseUploadBuffer()`에서 `m_cpPlantsUploadBuffer.Reset()`을 호출 중 → CPU `std::vector<BillboardInput>`에 먼저 채운 뒤 `DEFAULT` 버퍼와 업로드 버퍼를 분리해 업로드하고, `m_PlantsBufferView`는 `DEFAULT` 버퍼를 가리키도록 수정 필요.
- `::memcpy(&m_pMappedPlantsUploadBuffer + ...)` 포인터 주소 오타 및 `continue`로 인한 인덱스 공백 문제 (`std::vector`에 `push_back`으로 해결 가능).
- 지형 범위(`scaleX * m_nColSlice * 0.5f`) 및 고도 필터링 조건(`m_maxHeight / (pos.y / scaleY) > 0.8f` 역전 및 0 나눗셈) 수정 필요.
- `CTerrainObject::DrawObject()` 내부에서 PSO 전환 없이 `DrawInstanced`를 호출 중 → `CScene::DrawObjects()`가 오브젝트당 `GetRenderState()`로 PSO를 1회 설정하므로, 별도 빌보드 오브젝트 클래스(`ERenderState::Billboard` 반환)로 분리하는 것이 현재 구조에 맞음.

### E. `Texture2DArray` (`t3`) 로딩 및 바인딩
- `Resources/Flower01.dds`, `Flower02.dds`, `Grass01.dds`, `Grass02.dds` 4개를 `Texture2DArray`(`DepthOrArraySize = 4`) 리소스로 묶어 SRV를 생성하고, 빌보드 드로우 시 루트 파라미터 6번(`t3`)에 `SetGraphicsRootDescriptorTable(6, ...)`로 바인딩하는 구현 필요.

---

## 5. 새 에이전트 시작 메시지 예시

> `BILLBOARD_HANDOFF.md`를 읽고 `Assignment02` 브랜치의 현재 상태를 확인해 주세요. 문서에 정리된 수정 항목 중 `Config.h`, `Shader.cpp`, `Shaders.hlsl`부터 차례로 점검하면서 이어가겠습니다.
