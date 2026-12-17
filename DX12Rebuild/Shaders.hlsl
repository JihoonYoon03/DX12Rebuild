cbuffer cbGameObjInfo : register(b0)
{
    matrix gmtxWorld;
    matrix gmtxWorldInv;
};

cbuffer cbMaterial : register(b1)
{
	//순수한 기본 색상
    float4 f4AlbedoColor;
	//자체 발광 색상
    float4 f4EmissiveColor;

	//= Roughness의 반대
    float fGlossiness;
    float fMetallic;
    float fSpecularHighlight;
	//광택 반사 정도
    float fGlossyReflection;
    float2 f2Tiling;
};

//드로우 콜 한 번동안은 유지되는 데이터
cbuffer cbSceneInfo : register(b2)
{
    matrix gmtxView;
    matrix gmtxProjection;
    matrix gmtxViewSky;
    float3 gf3CameraPos;
    float fElapsedTime;
}

cbuffer cbShadowInfo : register(b3)
{
    matrix gmtxLightViewProjNear;
    matrix gmtxLightViewProjFar;
    float3 sunlightDir;
    uint   shadowMapSize;
    uint   cascadeIndex;
}

Texture2D baseTex : register(t0);
Texture2D normalMap : register(t1);
Texture2D maskTex : register(t2);
Texture2DArray grassTexArray : register(t3);
Texture2DArray shadowMap : register(t4);

SamplerState sampleWrap : register(s0);
SamplerState sampleClamp : register(s1);
SamplerComparisonState sampleShadowMap : register(s2);

float srand(float seed)
{
    return frac(sin(seed * 12.9898f + fElapsedTime * 78.233f) * 43758.5453f) * 2.0f - 1.0f;
}


////////////////////////////////////////////////////////////////////////////////////

struct VS_INPUT
{
    float3 pos : POSITION;
    float4 color : COLOR;
    float2 uv : TEXCOORD;
    float3 normal : NORMAL;
};

struct VS_OUTPUT
{
    float4 pos : SV_Position;
    float4 posNoDivNear : NODIVISION0;
    float4 posNoDivFar : NODIVISION1;
    float4 color : COLOR;
    float2 uv : TEXCOORD;
    float3 wpos : POSITION;
    float3 normal : NORMAL;
};

VS_OUTPUT VSMain(VS_INPUT input)
{
    VS_OUTPUT output;
    float4 wpos = mul(float4(input.pos, 1), gmtxWorld);
    output.pos = mul(mul(wpos, gmtxView), gmtxProjection);
    output.posNoDivNear = mul(wpos, gmtxLightViewProjNear);
    output.posNoDivFar = mul(wpos, gmtxLightViewProjFar);
    output.color = input.color;
    output.uv = input.uv;
    output.wpos = mul(float4(input.pos, 1), gmtxWorld);
    output.normal = mul(float4(input.normal, 0), transpose(gmtxWorldInv));
    
    return output;
}

VS_OUTPUT VSSky(VS_INPUT input)
{
    VS_OUTPUT output;
    float4 wpos = mul(float4(input.pos, 1), gmtxWorld);
    output.pos = mul(mul(wpos, gmtxViewSky), gmtxProjection);
    output.posNoDivNear = 0;
    output.posNoDivFar = 0;
    output.color = input.color;
    output.uv = input.uv;
    output.wpos = mul(float4(input.pos, 1), gmtxWorld);
    output.normal = mul(float4(input.normal, 0), transpose(gmtxWorldInv));
    
    return output;
}

struct VS_INPUT_BILLBOARD
{
    float3 pos : POSITION;
    float2 size : SIZE;
};

struct VS_OUTPUT_BILLBOARD
{
    float4 pos : POSITION;
    float2 size : SIZE;
    uint index : PRIMITIVEID;
};

VS_OUTPUT_BILLBOARD VSBillboard(VS_INPUT_BILLBOARD input, uint instanceID : SV_InstanceID)
{
    VS_OUTPUT_BILLBOARD output;
    output.pos = mul(float4(input.pos, 1), gmtxWorld);
    output.size = input.size;
    output.index = instanceID % 3;
    return output;
}

struct VS_PARTICLE
{
    float3 pos : POSITION;
    float3 vel : VELOCITY;
    float2 size : SIZE;
    float age : AGE;
    float lifeTime : LIFETIME;
    uint isParticle : ISPARTICLE;
};

VS_PARTICLE VSParticle(VS_PARTICLE input)
{
    return input;
}

float4 VSShadow(VS_INPUT input) : SV_Position
{
    float4 pos = mul(mul(float4(input.pos, 1.0f), gmtxWorld),
        cascadeIndex == 0 ? gmtxLightViewProjNear : gmtxLightViewProjFar);
    return pos;
}

////////////////////////////////////////////////////////////////////////////////////

struct GS_OUTPUT_BILLBOARD
{
    float4 pos : SV_Position;
    float3 wpos : POSITION;
    float4 posNoDivNear : NODIVISION0;
    float4 posNoDivFar : NODIVISION1;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD;
    uint index : PRIMITIVEID;
};

struct BillboardPosOut
{
    float4 pos;
    float3 wpos;
    float4 posNoDivNear;
    float4 posNoDivFar;
    float3 normal;
    float2 uv;
};

GS_OUTPUT_BILLBOARD BillboardPosYaw(
    VS_OUTPUT_BILLBOARD input, int seq)
{
    float3 up = float3(0.0f, 1.0f, 0.0f);
    float3 look = gf3CameraPos - input.pos.xyz;
    look.y = 0.0f;
    look = length(look) > 0.0001f ? normalize(look) : float3(0.0f, 0.0f, -1.0f);
    float3 right = normalize(cross(look, up));
    
    float halfW = input.size.x * 0.5f;
    float H = input.size.y;
        
    //input을 중앙 하단 점으로 생각하고 계산함
    float4 position
    = float4(input.pos.xyz + ((right * halfW) * (trunc(seq / 2) * 2 - 1))
                            + ((up * H) * (seq % 2))
            , 1.0f);
    
    //float4 positions[4] =
    //{
        //좌하단
        //float4(wpos.xyz - (right * halfW), 1.0f),
        //좌상단
        //float4(wpos.xyz - (right * halfW) + (up * H), 1.0f),
        //우하단
        //float4(wpos.xyz + (right * halfW), 1.0f),
        //우상단
        //float4(wpos.xyz + (right * halfW) + (up * H), 1.0f)
    //};
    
    float2 UV = float2(trunc(seq / 2), (seq + 1) % 2);
    //float2 UVs[4] =
    //{
        //float2(0.0f, 1.0f),
        //float2(0.0f, 0.0f),
        //float2(1.0f, 1.0f),
        //float2(1.0f, 0.0f)
    //};
    
    matrix mtxViewProj = mul(gmtxView, gmtxProjection);
    
    GS_OUTPUT_BILLBOARD output;
    output.pos = mul(position, mtxViewProj);
    output.wpos = position.xyz;
    output.posNoDivNear = mul(position, gmtxLightViewProjNear);
    output.posNoDivFar = mul(position, gmtxLightViewProjFar);
    output.normal = look;
    output.uv = UV;
    output.index = input.index;
    
    return output;
}

GS_OUTPUT_BILLBOARD BillboardPosYawPitch(
    VS_OUTPUT_BILLBOARD input, int seq)
{
    float3 up = float3(0.0f, 1.0f, 0.0f);
    float3 look = gf3CameraPos - input.pos.xyz;
    look = length(look) > 0.0001f ? normalize(look) : float3(0.0f, 0.0f, -1.0f);
    float3 right = normalize(cross(look, up));
    up = normalize(cross(right, look));
    
    float halfW = input.size.x * 0.5f;
    float halfH = input.size.y * 0.5f;
        
    //input을 중심점으로 생각하고 계산함
    float4 position
    = float4(input.pos.xyz + ((right * halfW) * (trunc(seq / 2) * 2 - 1))
                            + ((up * halfH) * ((seq % 2) * 2 - 1))
            , 1.0f);
    
    float2 UV = float2(trunc(seq / 2), (seq + 1) % 2);
    
    matrix mtxViewProj = mul(gmtxView, gmtxProjection);
    
    GS_OUTPUT_BILLBOARD output;
    output.pos = mul(position, mtxViewProj);
    output.wpos = position.xyz;
    output.posNoDivNear = mul(position, gmtxLightViewProjNear);
    output.posNoDivFar = mul(position, gmtxLightViewProjFar);
    output.normal = look;
    output.uv = UV;
    output.index = input.index;
    
    return output;
}

[maxvertexcount(4)]
void GSBillboardYaw(
    point VS_OUTPUT_BILLBOARD input[1],
    inout TriangleStream<GS_OUTPUT_BILLBOARD> outStream)
{
    for (int i = 0; i < 4; ++i)
    {
        outStream.Append(BillboardPosYaw(input[0], i));
    }
}

[maxvertexcount(4)]
void GSBillboardYawPitch(
    point VS_OUTPUT_BILLBOARD input[1],
    inout TriangleStream<GS_OUTPUT_BILLBOARD> outStream)
{
    for (int i = 0; i < 4; ++i)
    {
        outStream.Append(BillboardPosYawPitch(input[0], i));
    }
}

struct GS_OUTPUT_PARTICLE
{
    float4 pos : SV_Position;
    float2 uv : TEXCOORD;
    float age : AGE;
    float lifeTime : LIFETIME;
};

[maxvertexcount(4)]
void GSParticle(
    point VS_PARTICLE input[1],
    inout TriangleStream<GS_OUTPUT_PARTICLE> outStream)
{
    if (input[0].isParticle == 0)
        return;
    
    VS_OUTPUT_BILLBOARD param;
    param.pos = float4(input[0].pos, 1.0f);
    param.size = input[0].size;
    param.index = 0;
    
    GS_OUTPUT_PARTICLE output;
    output.age = input[0].age;
    output.lifeTime = input[0].lifeTime;
    
    for (int i = 0; i < 4; ++i)
    {
        GS_OUTPUT_BILLBOARD funcOut = BillboardPosYawPitch(param, i);
        output.pos = funcOut.pos;
        output.uv = funcOut.uv;
        outStream.Append(output);
    }
}

[maxvertexcount(32)]
void GSParticleSO(point VS_PARTICLE input[1],
                        uint primID : SV_PrimitiveID,
                        inout PointStream<VS_PARTICLE> outstream)
{
    VS_PARTICLE p = input[0];
    p.age += fElapsedTime;
    p.vel.y += -9.8f * fElapsedTime;
    p.pos += p.vel * fElapsedTime;
    
    if (p.isParticle)
    {
        if (p.age < p.lifeTime)
        {
            //살아있는 것만 다음 프레임 버퍼에 기록함
            outstream.Append(p);
        }
    }
    else
    {
        //파티클이 아닌 경우 => 정점들 새로 생성
        for (int i = 0; i < 32; ++i)
        {
            VS_PARTICLE child = p;
            child.isParticle = 1;
            child.age = 0.0f;
            child.size = input[0].size;
            child.lifeTime = input[0].lifeTime;
            child.pos = input[0].pos;
            
            float3 randomDir =
                    float3(
                        srand(i + primID + 0.1f),
                        srand(i + primID + 1.7f),
                        srand(i + primID + 2.9f));
            
            float speed = 5.0f;
            child.vel = normalize(input[0].vel + randomDir * 0.5f) * speed;
            outstream.Append(child);
        }
    }
}


////////////////////////////////////////////////////////////////////////////////////

float SampleShadow(float3 shadowUVW, float depth, float3 texelSize)
{
    float shadowFactor = 0.0f;
    //인접 텍셀 샘플링해서 블렌딩 -> 경계 계단현상 완화, 반그림자 구현
    //상단
    shadowFactor += shadowMap.SampleCmpLevelZero(sampleShadowMap, shadowUVW + float3(-1.0f, 1.0f, 0.0f) * texelSize, depth) * 1.0f / 20.0f;
    shadowFactor += shadowMap.SampleCmpLevelZero(sampleShadowMap, shadowUVW + float3(0.0f, 1.0f, 0.0f) * texelSize, depth) * 2.0f / 20.0f;
    shadowFactor += shadowMap.SampleCmpLevelZero(sampleShadowMap, shadowUVW + float3(1.0f, 1.0f, 0.0f) * texelSize, depth) * 1.0f / 20.0f;
    //중단
    shadowFactor += shadowMap.SampleCmpLevelZero(sampleShadowMap, shadowUVW + float3(-1.0f, 0.0f, 0.0f) * texelSize, depth) * 2.0f / 20.0f;
    shadowFactor += shadowMap.SampleCmpLevelZero(sampleShadowMap, shadowUVW, depth) * 8.0f / 20.0f;
    shadowFactor += shadowMap.SampleCmpLevelZero(sampleShadowMap, shadowUVW + float3(1.0f, 0.0f, 0.0f) * texelSize, depth) * 2.0f / 20.0f;
    //하단
    shadowFactor += shadowMap.SampleCmpLevelZero(sampleShadowMap, shadowUVW + float3(-1.0f, -1.0f, 0.0f) * texelSize, depth) * 1.0f / 20.0f;
    shadowFactor += shadowMap.SampleCmpLevelZero(sampleShadowMap, shadowUVW + float3(0.0f, -1.0f, 0.0f) * texelSize, depth) * 2.0f / 20.0f;
    shadowFactor += shadowMap.SampleCmpLevelZero(sampleShadowMap, shadowUVW + float3(1.0f, -1.0f, 0.0f) * texelSize, depth) * 1.0f / 20.0f;
    return shadowFactor;
}

//텍스쳐 사용 시 albedoColor는 텍스쳐 색상 사용
float4 Lighting(float3 worldPos, float4 posNoDivNear, float4 posNoDivFar, float3 normal, float4 albedoColor)
{
    float3 lightColor = float3(0.96f, 0.9f, 0.85f);
    normal = normalize(normal);
    
    //Ambient
    float3 ambient = 0.2f * lightColor * albedoColor.rgb;
        
    float3 diffuse = saturate(dot(normal, -sunlightDir))
                        * lightColor
                        * albedoColor.rgb;
        
    //Specular
    float3 refNormal = reflect(sunlightDir, normal);
    
    float3 specular = float3(0.0f, 0.0f, 0.0f);
    if (fSpecularHighlight > 0.0f)
    {
        specular = pow(
                        max(
                            dot(refNormal
                            , normalize(gf3CameraPos - worldPos))
                        , 0)
                    , fSpecularHighlight)
                    * lightColor
                    * albedoColor.rgb
                    * 0.4f; // 감쇠
    }
    
    //Shadow Mapping
    //광원 좌표계
    float3 texelSize = 1.0f / shadowMapSize;
    texelSize.z = 1.0f;
    
    //원근 투영 나누기
    float3 projNear = posNoDivNear.xyz / posNoDivNear.w;
    //현재 픽셀이 그림자 맵 경계면인지 판단
    float edge = max(abs(projNear.x), abs(projNear.y));
    
    float shadowFactor = 1.0f;
    
    //근거리 그림자
    if (edge < 0.85f)
    {
        float3 nearUVW = float3(projNear.x * 0.5f + 0.5f, -projNear.y * 0.5f + 0.5f, 0.0f);
        shadowFactor = SampleShadow(nearUVW, saturate(projNear.z), texelSize);
    }
    else
    {
        float3 projFar = posNoDivFar.xyz / posNoDivFar.w;
        float3 farUVW = float3(projFar.x * 0.5f + 0.5f, -projFar.y * 0.5f + 0.5f, 1.0f);
        float farShadow = SampleShadow(farUVW, saturate(projFar.z), texelSize);
        
        //근거리-원거리 경계 부분 그림자
        if (edge < 0.98f)
        {
            float3 nearUVW = float3(projNear.x * 0.5f + 0.5f, -projNear.y * 0.5f + 0.5f, 0.0f);
            float nearShadow = SampleShadow(nearUVW, saturate(projNear.z), texelSize);
            float blend = smoothstep(0.85f, 0.98f, edge);
            shadowFactor = lerp(nearShadow, farShadow, blend);
        }
        //원거리 그림자
        else
        {
            shadowFactor = farShadow;
        }
    }
    
    return float4(ambient + (diffuse + specular) * shadowFactor + f4EmissiveColor.rgb, albedoColor.a);
}

float4 PSMain(VS_OUTPUT input) : SV_Target
{
    return Lighting(
        input.wpos,
        input.posNoDivNear,
        input.posNoDivFar,
        input.normal,
        input.color * f4AlbedoColor
    );
}

float4 PSTex(VS_OUTPUT input) : SV_Target
{
    return Lighting(
        input.wpos,
        input.posNoDivNear,
        input.posNoDivFar,
        input.normal,
        baseTex.Sample(sampleWrap, input.uv * f2Tiling) * f4AlbedoColor
    );
}

//Unlit
float4 PSSky(VS_OUTPUT input) : SV_Target
{
    return baseTex.Sample(sampleClamp, input.uv * f2Tiling);
}

float4 PSUnlit(VS_OUTPUT input) : SV_Target
{
    return input.color * f4AlbedoColor;
}

//머터리얼이 텍스쳐 관리하도록 해서 수정 필요
float4 PSNormalMap(VS_OUTPUT input) : SV_Target
{
    
    float2 normalUV;
    normalUV.x = input.uv.x;
    normalUV.y = 1 - input.uv.y;
    
    //노멀은 요소별로 -1~1, 노멀맵은 0~1사이 값을 가지므로, 노멀맵 색상 *2 - 1 해줘야함
    //추가로, 노멀맵은 z가 위쪽 방향임을 가정하므로, 스위즐링을 통해 z와 y를 바꿔줘야 함.
    float3 normal = normalMap.Sample(sampleWrap, normalUV).xzy * 2 - 1;
    //원본 노멀맵의 G가 역방향이어서, 값에 음수를 곱해줘야 함.
    normal.z = -normal.z;
    
    //노멀맵은 일단 타일링 끄기 << 현재 지형 전체 형상을 노멀맵으로 딴 상태
    //기본 텍스쳐 색상 * 머터리얼 베이스 색상 * 노멀에 따른 빛 받는 양
    return Lighting(
        input.wpos,
        input.posNoDivNear,
        input.posNoDivFar,
        normal,
        baseTex.Sample(sampleWrap, input.uv * f2Tiling) * f4AlbedoColor
    );

}

float4 PSUI(VS_OUTPUT input) : SV_Target
{
    return baseTex.Sample(sampleWrap, input.uv) * f4AlbedoColor;
}

float4 PSMaskedUI(VS_OUTPUT input) : SV_Target
{
    float Speed = 0.2f;
    float dTime = frac(fElapsedTime * Speed);
    return maskTex.Sample(sampleWrap, input.uv).r * (baseTex.Sample(sampleWrap, input.uv + dTime) + 0.1f);
}

float4 PSBillboard(GS_OUTPUT_BILLBOARD input) : SV_Target
{
    float3 uvw = float3(input.uv, input.index);
    //텍스쳐 경계 번짐을 막기 위해 Clamp모드 샘플러 사용
    float4 tex = grassTexArray.Sample(sampleClamp, uvw);
    clip(tex.a - 0.1f);
    
    //휘도 공식
    float BT601 = 0.299 * tex.r + 0.587 * tex.g + 0.114 * tex.b;
    //채도 죽이기
    float weight = 0.5f;
    float4 colorModified = tex * (1 - weight) + BT601 * weight;
    return Lighting(
        input.wpos,
        input.posNoDivNear,
        input.posNoDivFar,
        input.normal,
        colorModified);
}

//쉐도우 맵에 빌보드 오브젝트 기록 시, 투명 부분은 제외하도록 하는 픽셀쉐이더
//리턴값 없음.
void PSBillboardShadow(GS_OUTPUT_BILLBOARD input)
{
    float3 uvw = float3(input.uv, input.index);
    //텍스쳐 경계 번짐을 막기 위해 Clamp모드 샘플러 사용
    float4 tex = grassTexArray.Sample(sampleClamp, uvw);
    clip(tex.a - 0.1f);
}

float4 PSParticle(GS_OUTPUT_PARTICLE input) : SV_Target
{
    //파티클 텍스쳐를 통한 방식
    //float4 outColor = baseTex.Sample(sampleClamp, input.uv);
    
    //단순 원형 파티클
    float4 outColor = float4(1.0f, 0.3f, 0.0f, 1.0f);
    outColor.a = max(0.0f, 1.0f - length((input.uv - 0.5f) * 2));
    outColor.a *= (1 - input.age / input.lifeTime);

    return outColor;
}