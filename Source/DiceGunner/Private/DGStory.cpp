#include "DGStory.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"
#include "TimerManager.h"

namespace
{
    void PlayStoryCue(UDGStory& Story, bool bRadio)
    {
        constexpr int32 SampleRate = 24000;
        constexpr float NoteSeconds = 0.30f;
        const float Frequencies[] = {392.f, 440.f, 494.f, 392.f, 330.f, 392.f, 440.f, 392.f};
        constexpr int32 NoteCount = UE_ARRAY_COUNT(Frequencies);
        const float Duration = bRadio ? NoteCount * NoteSeconds : 0.56f;
        TArray<int16> PCM;
        PCM.SetNumUninitialized(FMath::RoundToInt(Duration * SampleRate));
        for (int32 Index = 0; Index < PCM.Num(); ++Index)
        {
            const float Time = static_cast<float>(Index) / SampleRate;
            const float LocalTime = FMath::Fmod(Time, NoteSeconds);
            const float Frequency = bRadio ? Frequencies[FMath::Min(
                FMath::FloorToInt(Time / NoteSeconds), NoteCount - 1)] : 738.f;
            const float Decay = FMath::Clamp(((bRadio ? 0.29f : 0.21f) - LocalTime) / 0.065f, 0.f, 1.f);
            const float Envelope = FMath::Min(FMath::Clamp(LocalTime / 0.014f, 0.f, 1.f), Decay);
            const float Phase = 2.f * PI * Frequency * LocalTime;
            const float Signal = FMath::Sin(Phase) + 0.25f * FMath::Sin(Phase * (bRadio ? 2.f : 1.5f));
            PCM[Index] = static_cast<int16>(32767.f * (bRadio ? 0.1f : 0.22f) * Signal * Envelope);
        }
        USoundWaveProcedural* Wave = NewObject<USoundWaveProcedural>(&Story);
        Wave->SetSampleRate(SampleRate);
        Wave->NumChannels = 1;
        Wave->Duration = Duration;
        Wave->QueueAudio(reinterpret_cast<const uint8*>(PCM.GetData()), PCM.Num() * sizeof(int16));
        if (UAudioComponent* Playback = UGameplayStatics::SpawnSound2D(&Story, Wave))
        {
            FTimerHandle StopTimer;
            Story.GetWorld()->GetTimerManager().SetTimer(StopTimer,
                FTimerDelegate::CreateWeakLambda(Playback, [Playback]() { Playback->Stop(); }), Duration + 0.08f, false);
        }
    }
}

UDGStorySettings::UDGStorySettings()
{
    Calls = {
        {1, {
            {TEXT("작전관"), TEXT("여기는 본토 작전실. 들리나? 자네 임무를 지휘할 작전관이다. 작전관님이라고 부르면 돼. 사전 설명은 받았겠지만, 맡게 될 임무를 다시 짚어 주지.")},
            {TEXT("작전관"), TEXT("원래 두 명이 맡는 자리야. 그런데 본토에 ‘일’이 좀 생겼어. 사람이 모자라서 이번에는 자네 혼자 맡아야 하네.")},
            {TEXT("작전관"), TEXT("일주일 뒤에는 자네와 교대할 인원을 보내겠네. 그때까지 등대를 맡아 주게.")},
            {TEXT("작전관"), TEXT("매일 밤 바다괴수들이 등대로 몰려온다. 놈들한테서 등대를 지키는 게 자네 임무야. 낮에는 습격이 없어. 이유는 우리도 아직 모른다.")},
            {TEXT("작전관"), TEXT("낮에는 등대에서 특수한 ‘에너지’가 만들어진다. 그걸로 수리 콘솔에서 등대를 고치고, 작업대에서 무기를 강화해. 밤에 놈들을 쓰러뜨려도 에너지를 회수할 수 있고.")},
            {TEXT("플레이어"), TEXT("작전관님, 탄약은 어디서 보급받습니까?")},
            {TEXT("작전관"), TEXT("탄약? 그게 뭔가? 그게 ‘행운의 신’의 축복보다 강한 건가?")},
            {TEXT("작전관"), TEXT("…자네, 정말 설명을 들은 거 맞나? 잘 듣게. 재장전하면 주사위 눈으로 장탄수가 정해지고, 장전한 탄환마다 주사위를 한 번씩 더 굴린다.")},
            {TEXT("작전관"), TEXT("그 눈이 탄환의 위력과 효과를 정해. 화면 오른쪽 아래 금색 주사위가 다음 탄이야. 적을 쓰러뜨려 얻는 액세서리로 특정 눈을 강화할 수도 있네.")},
            {TEXT("작전관"), TEXT("준비가 끝나면 침대에서 쉬게. 해가 지면 난간에서 방어를 시작한다. 미안하지만 지금 바빠서 이만 끊겠네.")},
            {TEXT("통신기"), TEXT("신호가 끊겼다.")}
        }},
        {2, {
            {TEXT("작전관"), TEXT("여기는 본토 작전실. 첫날 임무는 어땠나?")},
            {TEXT("플레이어"), TEXT("등대는 지켰습니다. 해가 뜨니 놈들도 물러갔고요.")},
            {TEXT("작전관"), TEXT("수고했네. 밤새 에너지가 좀 쌓였을 걸세. 작업대에서 무기를 강화하거나 수리 콘솔로 등대를 고쳐 보게.")},
            {TEXT("플레이어"), TEXT("작전관님, 그 에너지라는 건 정확히 뭡니까?")},
            {TEXT("작전관"), TEXT("나도 모르네. 그건 내 권한으로도 열람할 수 없는 기밀이야. 다만 자네가 있는 곳이 단순한 등대는 아니라는 건 알아 두게.")},
            {TEXT("작전관"), TEXT("군에 오래 있으면서 배운 게 하나 있네. 기밀 사항은 모를수록 좋다.")},
            {TEXT("통신기"), TEXT("신호가 끊겼다.")}
        }}
    };
    RadioPrograms = {
        {1, {{TEXT("라디오"), TEXT("‘비바람에도 끄떡없는 선원용 장화! 항구 잡화점에서 만나 보세요.’")},
             {TEXT("라디오"), TEXT("지직… 오래된 노래 한 곡이 흘러나온다.")},
             {TEXT("플레이어"), TEXT("광고와 옛날 노래밖에 안 나온다.")}}},
        {2, {{TEXT("라디오 · 진행자"), TEXT("‘오늘은 바닷속에 사는 생물들을 알아봅니다. 햇빛도 닿지 않는 깊은 바다에서 물고기들은 어떻게 먹이를 찾을까요?’")},
             {TEXT("라디오 · 초대 손님"), TEXT("‘스스로 빛을 내는 종류도 있습니다. 어떤 아귀는 머리 앞에 달린 빛으로 먹이를 가까이 불러들이죠.’")},
             {TEXT("라디오 · 진행자"), TEXT("‘어두운 바다에서 불빛을 보고 다가갔더니, 그게 입 앞이었다는 거군요. 잠시 후에는 빛을 내는 오징어 이야기도 들어보죠.’")}}},
        {3, {{TEXT("라디오"), TEXT("‘항구로 돌아온 선원 여러분, 오늘도 수고하셨습니다.’")},
             {TEXT("라디오"), TEXT("진행자가 청취자의 신청곡을 소개한다.")}}}
    };
}

void UDGStory::BeginDay(int32 DayNumber)
{
    EndDay();
    Day = DayNumber;
    bRinging = true;
    PlayRing();
    GetWorld()->GetTimerManager().SetTimer(RingTimer, this, &UDGStory::PlayRing, 3.2f, true);
}

void UDGStory::EndDay()
{
    GetWorld()->GetTimerManager().ClearTimer(RingTimer);
    bRinging = false;
    ActiveLines.Reset();
    LineIndex = INDEX_NONE;
    bRadio = false;
}

void UDGStory::PlayRing()
{
    if (bRinging)
    {
        PlayStoryCue(*this, false);
    }
}

void UDGStory::OpenProgram(const FDGStoryProgram& Program, bool bFromRadio)
{
    ActiveLines = Program.Lines;
    bRadio = bFromRadio;
    LineIndex = 0;
}

void UDGStory::AnswerCall()
{
    if (!bRinging || IsOpen())
    {
        return;
    }
    bRinging = false;
    GetWorld()->GetTimerManager().ClearTimer(RingTimer);
    const FDGStoryProgram* Program = GetDefault<UDGStorySettings>()->Calls.FindByPredicate([this](const FDGStoryProgram& Entry)
    {
        return Entry.Day == Day && !Entry.Lines.IsEmpty();
    });
    if (Program)
    {
        OpenProgram(*Program, false);
    }
    else
    {
        OpenProgram({Day, {{TEXT("통신기"), TEXT("본토와의 정기 수신 확인이다. 새로 전달된 지시는 없다.")}}}, false);
    }
}

void UDGStory::TuneRadio(const TCHAR* Forecast)
{
    if (IsOpen())
    {
        return;
    }
    const FDGStoryProgram* Program = GetDefault<UDGStorySettings>()->RadioPrograms.FindByPredicate([this](const FDGStoryProgram& Entry)
    {
        return Entry.Day == Day && !Entry.Lines.IsEmpty();
    });
    FDGStoryProgram Broadcast = Program ? *Program
        : FDGStoryProgram{Day, {{TEXT("라디오"), FString::Printf(TEXT("‘등대 근무 %d일차. 오늘의 연안 방송을 시작합니다.’"), Day)},
            {TEXT("라디오"), TEXT("멀리서 음악이 들리다가 잡음에 묻힌다.")}}};
    Broadcast.Lines.Add({TEXT("라디오 · 연안 기상"), Forecast});
    OpenProgram(Broadcast, true);
    if (Day == 1)
    {
        PlayStoryCue(*this, true);
    }
}

void UDGStory::Advance()
{
    if (!IsOpen())
    {
        return;
    }
    ++LineIndex;
    if (ActiveLines.IsValidIndex(LineIndex))
    {
        return;
    }
    if (Day == 1 && !bRadio)
    {
        bBriefingComplete = true;
    }
    ActiveLines.Reset();
    LineIndex = INDEX_NONE;
    bRadio = false;
}
