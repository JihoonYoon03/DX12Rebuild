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
    float  fTime;
}

Texture2D baseTex : register(t0);
Texture2D normalMap : register(t1);
Texture2D maskTex : register(t2);
Texture2DArray grassTexArray : register(t3);

SamplerState sampleWrap : register(s0);
SamplerState sampleClamp : register(s1);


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
    float4 color : COLOR;
    float2 uv : TEXCOORD;
    float3 wpos : POSITION;
    float3 normal : NORMAL;
};

VS_OUTPUT VSMain(VS_INPUT input)
{
    VS_OUTPUT output;
    output.pos = mul(mul(mul(float4(input.pos, 1), gmtxWorld), gmtxView), gmtxProjection);
    output.color = input.color;
    output.uv = input.uv;
    output.wpos = mul(float4(input.pos, 1), gmtxWorld);
    output.normal = mul(float4(input.normal, 0), transpose(gmtxWorldInv));
    
    return output;
}

VS_OUTPUT VSSky(VS_INPUT input)
{
    VS_OUTPUT output;
    output.pos = mul(mul(mul(float4(input.pos, 1), gmtxWorld), gmtxViewSky), gmtxProjection);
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
    float3 pos : POSITION;
    float2 size : SIZE;
    uint   index : PRIMITIVEID;
};

VS_OUTPUT_BILLBOARD VSBillboard(VS_INPUT_BILLBOARD input, uint instanceID : SV_InstanceID)
{
    VS_OUTPUT_BILLBOARD output;
    output.pos = mul(float4(input.pos, 1), gmtxWorld).xyz;
    output.size = input.size;
    output.index = instanceID % 3;
    return output;
}


////////////////////////////////////////////////////////////////////////////////////

struct GS_OUTPUT_BILLBOARD
{
    float4 pos : SV_Position;
    float3 wpos : POSITION;
    float3 normal : NORMAL;
    float2 uv : TEXCOORD;
    uint index : PRIMITIVEID;
};

[maxvertexcount(4)]
void GSBillboard(point VS_OUTPUT_BILLBOARD input[1],
                 inout TriangleStream<GS_OUTPUT_BILLBOARD> outStream)
{
    float3 up = float3(0.0f, 1.0f, 0.0f);
    float3 look = gf3CameraPos - input[0].pos;
    look.y = 0.0f;
    look = length(look) > 0.0001f ? normalize(look) : float3(0.0f, 0.0f, -1.0f);
    float3 right = normalize(cross(look, up));
    
    float halfW = input[0].size.x * 0.5f;
    float H = input[0].size.y;
        
    float4 positions[4] =
    {
        //좌하단
        float4(input[0].pos - (right * halfW),            1.0f),
        //좌상단
        float4(input[0].pos - (right * halfW) + (up * H), 1.0f),
        //우하단
        float4(input[0].pos + (right * halfW),            1.0f),
        //우상단
        float4(input[0].pos + (right * halfW) + (up * H), 1.0f)
    };
    
    float2 UVs[4] =
    {
        float2(0.0f, 1.0f),  
        float2(0.0f, 0.0f),  
        float2(1.0f, 1.0f),  
        float2(1.0f, 0.0f)
    };
    
    matrix mtxViewProj = mul(gmtxView, gmtxProjection);
    
    GS_OUTPUT_BILLBOARD output;
    for (int i = 0; i < 4; ++i)
    {
        output.pos = mul(positions[i], mtxViewProj);
        output.wpos = positions[i].xyz;
        output.normal = look;
        output.uv = UVs[i];
        output.index = input[0].index;
        outStream.Append(output);
    }
}


////////////////////////////////////////////////////////////////////////////////////

//텍스쳐 사용 시 albedoColor는 텍스쳐 색상 사용
float4 Lighting(float3 worldPos, float3 normal, float4 albedoColor)
{
    float3 lightColor = float3(0.96f, 0.9f, 0.85f);
    
    //Ambient
    float3 ambient = 0.2f * lightColor * albedoColor.rgb;
    
    //Diffuse
    //임시 방향광
    float3 lightNormal;
    lightNormal.x = -600.0f;
    lightNormal.y = 100.0f;
    lightNormal.z = -1000.0f;
    lightNormal = normalize(lightNormal - worldPos);
    
    float3 diffuse = saturate(dot(normalize(normal), lightNormal)) * lightColor
                        * albedoColor.rgb;
        
    //Specular
    float3 refNormal = reflect(-lightNormal, normal);
    
    float3 specular = float3(0.0f, 0.0f, 0.0f);
    if (fSpecularHighlight > 0.0f)
    {
        specular = pow(max(dot(refNormal, normalize(gf3CameraPos - worldPos)), 0),
                        fSpecularHighlight) * lightColor * albedoColor.rgb;
    }

    return float4(ambient + diffuse + specular + f4EmissiveColor.rgb, albedoColor.a);
}

float4 PSMain(VS_OUTPUT input) : SV_Target
{
    return Lighting(input.wpos, input.normal, input.color * f4AlbedoColor);
}

float4 PSTex(VS_OUTPUT input) : SV_Target
{
    return Lighting(
            input.wpos,
            input.normal,
            baseTex.Sample(sampleWrap, input.uv * f2Tiling) * f4AlbedoColor);
}

//Unlit
float4 PSSky(VS_OUTPUT input) : SV_Target
{
    return baseTex.Sample(sampleWrap, input.uv * f2Tiling);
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
                   normal,
                   baseTex.Sample(sampleWrap, input.uv * f2Tiling) * f4AlbedoColor);

}

float4 PSUI(VS_OUTPUT input) : SV_Target
{
    return baseTex.Sample(sampleWrap, input.uv) * f4AlbedoColor;
}

float4 PSMaskedUI(VS_OUTPUT input) : SV_Target
{
    float Speed = 0.8f;
    float dTime = frac(fTime * Speed);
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
    return Lighting(input.wpos, input.normal, colorModified);
}