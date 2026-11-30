#include "DGWeather.h"

const FDGNightWeather& FDGNightWeather::ForDay(int32 Day)
{
    static const FDGNightWeather Weather[] = {
        {TEXT("Clear"), TEXT("오늘 밤은 맑겠습니다. 구름이 적어 별빛을 볼 수 있겠습니다."),
            {0.004f, 0.010f, 0.022f}, 0.028f, 4200.f, 0.85f, 0.38f, 0.32f, 0, 0.f, true, false},
        {TEXT("Cloudy"), TEXT("오늘 밤은 흐리겠습니다. 낮은 구름에 달빛과 별빛이 가려지겠습니다."),
            {0.025f, 0.031f, 0.047f}, 0.045f, 2800.f, 0.34f, 0.26f, 0.26f, 0, 0.f, false, false},
        {TEXT("Fog"), TEXT("오늘 밤 연안에 짙은 안개가 끼겠습니다. 먼바다의 시야가 크게 줄겠습니다."),
            {0.052f, 0.075f, 0.09f}, 0.12f, 400.f, 0.30f, 0.33f, 0.25f, 0, 0.f, false, false},
        {TEXT("Rain"), TEXT("오늘 밤은 비가 내리겠습니다. 바닷바람이 불며 빗줄기가 이어지겠습니다."),
            {0.019f, 0.032f, 0.052f}, 0.057f, 1700.f, 0.15f, 0.27f, 0.29f, 100, 0.23f, false, false},
        {TEXT("Storm"), TEXT("폭풍 예보입니다. 오늘 밤 강한 비바람과 번개가 예상됩니다."),
            {0.016f, 0.025f, 0.044f}, 0.072f, 1100.f, 0.08f, 0.21f, 0.23f, 185, 0.48f, false, true}
    };
    static_assert(UE_ARRAY_COUNT(Weather) == PresetCount);
    return Weather[(FMath::Max(1, Day) - 1) % PresetCount];
}

float FDGNightWeather::Lightning(float NightAge) const
{
    if (!bLightning)
    {
        return 0.f;
    }
    const float Phase = FMath::Fmod(NightAge + 5.7f, 13.4f);
    return FMath::Max(0.f, 1.f - FMath::Abs(Phase - 0.13f) / 0.13f)
        + 0.5f * FMath::Max(0.f, 1.f - FMath::Abs(Phase - 0.36f) / 0.10f);
}
