cbuffer cbPostProcess : register(b0)
{
    uint bEnableFXAA;
};

Texture2D<float4> inputTex : register(t0);
RWTexture2D<float4> outputTex : register(u0);
SamplerState sampleClamp : register(s0);

float CalcLuma(float3 rgb)
{
    return dot(rgb, float3(0.299f, 0.587f, 0.114f));
}

//하나의 쓰레드 그룹에 8*8개의 쓰레드 존재
//SV_DispatchThreadID로 전체 쓰레드중의 인덱스 = 텍스쳐의 현재 픽셀 위치 알아냄
[numthreads(8, 8, 1)]
void CSFXAA(uint3 tid : SV_DispatchThreadID)
{
//--------------------------------------
//[AI로 작성된 코드]
    //FXAA 방식
    
    uint width, height;
    //텍스쳐의 폭과 높이 가져오기
    inputTex.GetDimensions(width, height);
    if (tid.x >= width || tid.y >= height)
        return;

    //현재 픽셀 위치에서의 텍스쳐 값 가져오기
    //rgbM << rgb Middle이란 의미
    float3 rgbM = inputTex.Load(int3(tid.xy, 0)).rgb;
    if (bEnableFXAA == 0)
    {
        outputTex[tid.xy] = float4(rgbM, 1.0f);
        return;
    }

    //텍셀 하나의 사이즈 구한 뒤 uv값으로 변형
    float2 texelSize = 1.0f / float2(width, height);
    float2 uv = (tid.xy + 0.5f) * texelSize;

    //현재 기준 대각 방향의 색상 샘플링
    float sampleRange = 0.5f;
    float3 rgbNW = inputTex.SampleLevel(sampleClamp, uv + float2(-sampleRange, -sampleRange) * texelSize, 0).rgb;
    float3 rgbNE = inputTex.SampleLevel(sampleClamp, uv + float2(sampleRange, -sampleRange) * texelSize, 0).rgb;
    float3 rgbSW = inputTex.SampleLevel(sampleClamp, uv + float2(-sampleRange, sampleRange) * texelSize, 0).rgb;
    float3 rgbSE = inputTex.SampleLevel(sampleClamp, uv + float2(sampleRange, sampleRange) * texelSize, 0).rgb;

    //주변 픽셀들의 밝기를 계산
    float lumaM = CalcLuma(rgbM);
    float lumaNW = CalcLuma(rgbNW);
    float lumaNE = CalcLuma(rgbNE);
    float lumaSW = CalcLuma(rgbSW);
    float lumaSE = CalcLuma(rgbSE);

    //최소밝기와 최대 밝기를 구한 뒤, 차이를 저장
    float lumaMin = min(lumaM, min(min(lumaNW, lumaNE), min(lumaSW, lumaSE)));
    float lumaMax = max(lumaM, max(max(lumaNW, lumaNE), max(lumaSW, lumaSE)));
    float lumaRange = lumaMax - lumaMin;
    
    float4 finalColor = float4(rgbM, 1.0f);
    
    //대비가 작은 부분은 원본 유지
    //값에 따라 경계선으로 잡히는 부분 달라짐
    if (lumaRange > max(0.0312f, lumaMax * 0.125f))
    {
        //경계 방향 추정하기
        float2 dir;
        dir.x = -((lumaNW + lumaNE) - (lumaSW + lumaSE));
        dir.y = ((lumaNW + lumaSW) - (lumaNE + lumaSE));

        float dirReduce = max((lumaNW + lumaNE + lumaSW + lumaSE) * (0.25f * 0.25f), 1.0f / 128.0f);
        float rcpDirMin = 1.0f / (min(abs(dir.x), abs(dir.y)) + dirReduce);
        //블러 반경
        float blurRange = 4.0f;
        dir = clamp(dir * rcpDirMin, float2(-blurRange, -blurRange), float2(blurRange, blurRange)) * texelSize;

        //경계 방향을 따라 보간 샘플링
        float3 rgbA = 0.5f * (
        inputTex.SampleLevel(sampleClamp, uv + dir * (1.0f / 3.0f - 0.5f), 0).rgb +
        inputTex.SampleLevel(sampleClamp, uv + dir * (2.0f / 3.0f - 0.5f), 0).rgb);
        float3 rgbB = rgbA * 0.5f + 0.25f * (
        inputTex.SampleLevel(sampleClamp, uv + dir * -0.5f, 0).rgb +
        inputTex.SampleLevel(sampleClamp, uv + dir * 0.5f, 0).rgb);

        float lumaB = CalcLuma(rgbB);
        finalColor = (lumaB < lumaMin || lumaB > lumaMax) ? float4(rgbA, 1.0f) : float4(rgbB, 1.0f);
    }
//--------------------------------------
//[직접 작성한 코드]
    float vigStrength = 1.0f;
    finalColor *= saturate(1.0f - vigStrength * pow(distance(float2(0.5f, 0.5f), uv), 4));
    
    outputTex[tid.xy] = finalColor;
//--------------------------------------
}