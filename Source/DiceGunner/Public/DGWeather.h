#pragma once

#include "CoreMinimal.h"

class UAudioComponent;

struct FDGNightWeather
{
    static constexpr int32 PresetCount = 5;
    const TCHAR* Name;
    const TCHAR* KoreanName;
    const TCHAR* Forecast;
    const TCHAR* EnglishForecast;
    FLinearColor FogColor;
    float FogDensity;
    float FogStart;
    float Moonlight;
    float SkyLight;
    float SeaBrightness;
    int32 RainStreaks;
    float Wind;
    bool bStars;
    bool bLightning;
    float SurfAudio;
    float WindAudio;
    float RainAudio;

    static const FDGNightWeather& ForDay(int32 Day);
    float Lightning(float NightAge) const;
    UAudioComponent* PlayAmbience(UObject& WorldContext) const;
};
