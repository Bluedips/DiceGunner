#include "DGWeather.h"
#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"

const FDGNightWeather& FDGNightWeather::ForDay(int32 Day)
{
    static const FDGNightWeather Weather[] = {
        {TEXT("Clear"), TEXT("맑음"), TEXT("오늘 밤은 맑겠습니다. 구름이 적어 별빛을 볼 수 있겠습니다."),
            TEXT("Clear skies tonight, with little cloud cover and good visibility of the stars."),
            {0.004f, 0.010f, 0.022f}, 0.028f, 4200.f, 0.85f, 0.38f, 0.32f, 0, 0.f, true, false, 0.65f, 0.12f, 0.f},
        {TEXT("Cloudy"), TEXT("흐림"), TEXT("오늘 밤은 흐리겠습니다. 낮은 구름에 달빛과 별빛이 가려지겠습니다."),
            TEXT("Cloudy tonight. Low clouds will obscure the moon and stars."),
            {0.025f, 0.031f, 0.047f}, 0.045f, 2800.f, 0.34f, 0.26f, 0.26f, 0, 0.f, false, false, 0.45f, 0.57f, 0.f},
        {TEXT("Fog"), TEXT("안개"), TEXT("오늘 밤 연안에 짙은 안개가 끼겠습니다. 먼바다의 시야가 크게 줄겠습니다."),
            TEXT("Thick fog is expected along the coast tonight, with sharply reduced visibility out at sea."),
            {0.052f, 0.075f, 0.09f}, 0.12f, 400.f, 0.30f, 0.33f, 0.25f, 0, 0.f, false, false, 0.48f, 0.06f, 0.f},
        {TEXT("Rain"), TEXT("비"), TEXT("오늘 밤은 비가 내리겠습니다. 바닷바람이 불며 빗줄기가 이어지겠습니다."),
            TEXT("Rain is expected tonight, with steady showers and winds off the sea."),
            {0.019f, 0.032f, 0.052f}, 0.057f, 1700.f, 0.15f, 0.27f, 0.29f, 100, 0.23f, false, false, 0.32f, 0.32f, 0.7f},
        {TEXT("Storm"), TEXT("폭풍"), TEXT("폭풍 예보입니다. 오늘 밤 강한 비바람과 번개가 예상됩니다."),
            TEXT("A storm is expected tonight, with strong winds, heavy rain, and lightning."),
            {0.016f, 0.025f, 0.044f}, 0.072f, 1100.f, 0.08f, 0.21f, 0.23f, 185, 0.48f, false, true, 0.64f, 0.86f, 0.9f}
    };
    static_assert(UE_ARRAY_COUNT(Weather) == PresetCount);
    return Weather[(FMath::Max(1, Day) - 1) % PresetCount];
}

UAudioComponent* FDGNightWeather::PlayAmbience(UObject& WorldContext) const
{
    UWorld* World = WorldContext.GetWorld();
    if (!World || !World->bAllowAudioPlayback || !World->GetAudioDevice().IsValid())
    {
        return nullptr;
    }

    constexpr int32 SampleRate = 24000;
    constexpr int32 LoopSamples = SampleRate * 16;
    constexpr int32 CrossfadeSamples = SampleRate / 5;
    const TSharedRef<TArray<int16>, ESPMode::ThreadSafe> Samples = MakeShared<TArray<int16>, ESPMode::ThreadSafe>();
    Samples->SetNumUninitialized(LoopSamples + CrossfadeSamples);
    FRandomStream Noise(19321);
    float Low = 0.f;
    float Mid = 0.f;
    float RainTexture = 0.f;
    for (int32 Index = 0; Index < Samples->Num(); ++Index)
    {
        const float Time = static_cast<float>(Index) / SampleRate;
        const float White = Noise.FRandRange(-1.f, 1.f);
        Low += 0.017f * (White - Low);
        Mid += 0.09f * (White - Mid);
        RainTexture += 0.27f * (White - RainTexture);
        const float Swell = 0.55f + 0.35f * FMath::Sin(Time * PI / 2.f);
        const float Gust = 0.65f + 0.25f * FMath::Sin(Time * PI * 0.375f);
        const float ThunderTime = FMath::Max(0.f, Time - 7.f);
        const float Thunder = bLightning ? Low * 0.85f * FMath::Min(1.f, ThunderTime * 3.f) * FMath::Exp(-ThunderTime * 0.9f) : 0.f;
        const float Signal = SurfAudio * Swell * Low + WindAudio * Gust * (Mid - Low) * 0.55f
            + RainAudio * (White - RainTexture) * 0.12f + Thunder;
        (*Samples)[Index] = static_cast<int16>(32767.f * FMath::Clamp(Signal, -0.85f, 0.85f));
    }
    for (int32 Index = 0; Index < CrossfadeSamples; ++Index)
    {
        const float Blend = static_cast<float>(Index) / CrossfadeSamples;
        (*Samples)[Index] = FMath::RoundToInt(FMath::Lerp(
            static_cast<float>((*Samples)[LoopSamples + Index]), static_cast<float>((*Samples)[Index]), Blend));
    }
    Samples->SetNum(LoopSamples, EAllowShrinking::No);

    USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(&WorldContext);
    Wave->SetSampleRate(SampleRate);
    Wave->NumChannels = 1;
    Wave->Duration = INDEFINITELY_LOOPING_DURATION;
    const auto QueueLoop = [Samples](USoundWaveProcedural* Sound, int32)
    {
        Sound->QueueAudio(reinterpret_cast<const uint8*>(Samples->GetData()), Samples->Num() * sizeof(int16));
    };
    Wave->OnSoundWaveProceduralUnderflow.BindLambda(QueueLoop);
    QueueLoop(Wave, 0);
    return UGameplayStatics::SpawnSound2D(&WorldContext, Wave, 0.65f);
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
