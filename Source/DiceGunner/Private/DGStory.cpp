#include "DGStory.h"

#include "Components/AudioComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundWaveProcedural.h"
#include "TimerManager.h"

namespace
{
    constexpr const TCHAR* SevenNumber = TEXT("7220");
    constexpr const TCHAR* EightNumber = TEXT("5304");
    constexpr const TCHAR* NineNumber = TEXT("0909");
    void PlayArrivalCue(UDGStory& Story)
    {
        if (!Story.GetWorld()->GetAudioDevice().IsValid())
        {
            return;
        }
        constexpr int32 SampleRate = 24000;
        constexpr float Duration = 5.5f;
        TArray<int16> PCM;
        PCM.SetNumUninitialized(FMath::RoundToInt(SampleRate * Duration));
        FRandomStream Noise(821);
        float Low = 0.f;
        for (int32 Index = 0; Index < PCM.Num(); ++Index)
        {
            const float Time = static_cast<float>(Index) / SampleRate;
            const float White = Noise.FRandRange(-1.f, 1.f);
            Low += 0.035f * (White - Low);
            const float RotorEnvelope = FMath::SmoothStep(0.f, 2.2f, Time) * (1.f - FMath::SmoothStep(3.f, Duration, Time));
            const float RotorPulse = FMath::Pow(0.5f + 0.5f * FMath::Sin(Time * 2.f * PI * 14.f), 3.f);
            float Signal = RotorEnvelope * RotorPulse * (Low * 0.38f + 0.18f * FMath::Sin(Time * 2.f * PI * 57.f));
            for (const float Impact : {3.0f, 3.44f, 3.88f, 4.34f, 4.85f, 5.04f, 5.23f})
            {
                const float Age = Time - Impact;
                if (Age >= 0.f && Age < 0.18f)
                {
                    const float Tone = Impact < 4.8f ? 88.f : 190.f;
                    Signal += (0.22f * FMath::Sin(Age * 2.f * PI * Tone) + 0.10f * White) * FMath::Exp(-32.f * Age);
                }
            }
            PCM[Index] = static_cast<int16>(32767.f * FMath::Clamp(Signal, -0.8f, 0.8f));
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
            {TEXT("작전관"), TEXT("여기는 작전실. 8호 등대, 들리나? 자네 임무를 담당하는 작전관이다. 작전관님이라고 부르면 돼. 맡게 될 임무를 다시 짚어 주지.")},
            {TEXT("작전관"), TEXT("원래 두 명이 맡는 자리야. 군에 인력이 모자라 이번에는 자네 한 명만 8호 등대에 배치됐네.")},
            {TEXT("작전관"), TEXT("일주일 뒤에는 자네와 교대할 인원을 보내겠네. 그때까지 등대를 맡아 주게.")},
            {TEXT("작전관"), TEXT("매일 밤 바다괴수들이 등대로 몰려온다. 놈들한테서 등대를 지키는 게 자네 임무야. 놈들은 야행성이고 빛을 따라가는 습성이 있네. 낮에는 잠잠하지만, 해가 지면 등불을 보고 몰려오지.")},
            {TEXT("작전관"), TEXT("놈들 중 일부는 죽을 때 특수한 ‘에너지’를 뿜어내네. 등대가 그걸 흡수해서 저장하지. 날이 밝으면 모인 에너지로 수리 콘솔에서 등대를 고치거나 작업대에서 무기를 강화하게.")},
            {TEXT("플레이어"), TEXT("작전관님, 탄약은 어디서 보급받습니까?")},
            {TEXT("작전관"), TEXT("탄약? 그게 뭔가? 그게 ‘행운의 신’의 축복보다 강한 건가?")},
            {TEXT("작전관"), TEXT("…자네, 정말 설명을 들은 거 맞나? 잘 듣게. 재장전하면 주사위 눈으로 장탄수가 정해지고, 장전한 탄환마다 주사위를 한 번씩 더 굴린다.")},
            {TEXT("작전관"), TEXT("그 눈이 탄환의 위력과 효과를 정해. 화면 오른쪽 아래 금색 주사위가 다음 탄이야. 적을 쓰러뜨려 얻는 액세서리로 특정 눈을 강화할 수도 있네.")},
            {TEXT("작전관"), TEXT("준비가 끝나면 침대에서 쉬게. 해가 지면 난간에서 방어를 시작한다. 미안하지만 지금 바빠서 이만 끊겠네.")},
            {TEXT("통신기"), TEXT("신호가 끊겼다.")}
        }},
        {2, {
            {TEXT("작전관"), TEXT("여기는 작전실. 첫날 임무는 어땠나?")},
            {TEXT("플레이어"), TEXT("등대는 지켰습니다. 큰 놈을 쫒아냈더니 다른 놈들도 물러갔고요.")},
            {TEXT("작전관"), TEXT("수고했네. 밤새 에너지가 좀 쌓였을 걸세. 작업대에서 무기를 강화하거나 수리 콘솔로 등대를 고쳐 보게.")},
            {TEXT("플레이어"), TEXT("작전관님, 그 에너지라는 건 정확히 뭡니까?")},
            {TEXT("작전관"), TEXT("나도 모르네. 그건 내 권한으로도 열람할 수 없는 기밀이야.")},
            {TEXT("작전관"), TEXT("군에 오래 있으면서 배운 게 하나 있네. 기밀 사항은 모를수록 좋다.")},
            {TEXT("통신기"), TEXT("신호가 끊겼다.")}
        }}
    };
    NeighborIntro = {1, {
        {TEXT("통신기"), TEXT("잡음 너머로 낯선 여성의 목소리가 들린다.")},
        {TEXT("7호 등대"), TEXT("8호 등대, 들리세요? 여기는 7호예요. 방금 작전실과 교신을 끝낸 것 같아서 연락했어요.")},
        {TEXT("플레이어"), TEXT("잘 들립니다. 그쪽도 밤마다 습격을 받습니까?")},
        {TEXT("7호 등대"), FString::Printf(TEXT("네. 밤에 가까운 불빛이 하나 보이면 제 쪽일 거예요. 제 통신 번호는 %s예요. 건너편 9호는 %s고요."), SevenNumber, NineNumber), false, false, true},
        {TEXT("통신기"), TEXT("교신을 마쳤다.")}
    }};
    NeighborCalls = {
        {1, {
            {TEXT("플레이어"), TEXT("7호 등대, 들립니까? 여기는 8호 등대입니다.")},
            {TEXT("7호 등대"), TEXT("잘 들립니다. 밤에 바다를 보면 불빛들이 줄지어 보일 겁니다. 그중 바로 옆 불빛이 제 쪽이에요.")},
            {TEXT("플레이어"), TEXT("그쪽도 밤마다 습격을 받습니까?")},
            {TEXT("7호 등대"), TEXT("네. 해가 지기 전에 창과 난간을 한 번씩 확인해 둡니다. 날이 밝으면 또 연락하세요.")},
            {TEXT("통신기"), TEXT("교신을 마쳤다.")}
        }},
        {1, {
            {TEXT("플레이어"), TEXT("9호 등대, 여기는 8호입니다. 수신 상태 확인 부탁합니다.")},
            {TEXT("통신기"), TEXT("잠시 뒤 낮은 남성의 목소리가 응답한다.")},
            {TEXT("9호 등대"), TEXT("수신 양호. 낮이라 채널이 조용하군요. 필요한 게 있으면 이 주파수로 부르세요.")},
            {TEXT("플레이어"), TEXT("알겠습니다. 해가 지기 전에 다시 준비해야겠네요.")},
            {TEXT("통신기"), TEXT("교신을 마쳤다.")}
        }}
    };
    SevenDailyCalls = {
        {2, {
            {TEXT("7호 등대"), TEXT("8호 쪽, 좋은 아침이에요. 그러고 보니 이름이 뭐예요?")},
            {TEXT("플레이어"), TEXT("이름이요? 이상하네요. 기억이 안 납니다.")},
            {TEXT("7호 등대"), TEXT("자기 이름도 잊어요? 그럼 제 이름부터 알려드릴게요. 저는… 잠깐, 저도 생각이 안 나네요.")},
            {TEXT("7호 등대"), TEXT("첫날이 좀 힘들어서 그런가 봐요. 뭐, 기억날 때까지 그냥 8호라고 부를게요. 오늘도 힘내요, 8호.")},
            {TEXT("플레이어"), TEXT("그런데 첫날에 제 등대 통신 번호는 어떻게 알았어요?")},
            {TEXT("7호 등대"), FString::Printf(TEXT("여기 통신기가 붙어 있는 벽에 메모가 있었어요. ‘8호와 교신할 때는 %s로 걸 것’이라고 적혀 있었죠."), EightNumber)},
            {TEXT("통신기"), TEXT("교신을 마쳤다.")}
        }},
        {3, {
            {TEXT("7호 등대"), TEXT("8호, 교대하면 우리도 같은 곳으로 복귀하겠죠? 그때는 얼굴 보고 인사할 수 있겠네요.")},
            {TEXT("플레이어"), TEXT("그러면 좋겠네요. 돌아가면 제일 먼저 뭘 하고 싶어요?")},
            {TEXT("7호 등대"), TEXT("따뜻한 빵이 먹고 싶어요. 여기 건빵은 며칠을 먹어도 맛이 그대로네요.")},
            {TEXT("통신기"), TEXT("잠깐 더 이야기를 나누고 교신을 마쳤다.")}
        }},
        {4, {
            {TEXT("7호 등대"), TEXT("8호, 요 며칠 괴수들이 점점 많이 오는 것 같지 않아요? 그쪽 상황은 어때요?")},
            {TEXT("플레이어"), TEXT("여기도 그래요. 잠깐만 한눈을 팔아도 난간 아래에 가득합니다.")},
            {TEXT("7호 등대"), TEXT("저만 그렇게 느낀 게 아니었네요. 오늘 밤은 더 조심해야겠어요.")},
            {TEXT("통신기"), TEXT("교신을 마쳤다.")}
        }},
        {5, {
            {TEXT("7호 등대"), TEXT("8호, 어젯밤은 진짜 위험했어요. 새벽까지 버틸 수 있을지 몰랐어요.")},
            {TEXT("7호 등대"), TEXT("오늘 밤에도 그렇게 몰려오면… 또 버틸 수 있을까요?"), true}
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
             {TEXT("라디오 · 공익 안내"), TEXT("‘아이를 키우는 일, 혼자 감당하지 마세요. 출산과 양육 지원은 가까운 행정소에서 안내해 드립니다. 다음 세대가 자랄 수 있도록 우리 모두의 관심을 부탁드립니다.’")},
             {TEXT("라디오"), TEXT("진행자가 청취자의 신청곡을 소개한다.")}}},
        {5, {
            {TEXT("라디오 · 게스트"), TEXT("그런데 바다에 깔린 등대들에는 누가 있는 걸까요? 작년부터 매일 망원경으로 구경하는데, 등대마다 사람이 있는 것 같기는 해요. 그런데 헬기에서는 물건만 떨어뜨리더라고요.")},
            {TEXT("라디오"), TEXT("누군가 말을 끊는다. 의자가 밀리는 소리와 다급한 목소리가 뒤섞이다가 송신이 끊긴다.")},
            {TEXT("라디오 · 안내"), TEXT("방송국 사정으로 오늘 방송을 종료합니다. 청취자 여러분의 양해를 바랍니다.")}
        }}
    };
}

void UDGStory::BeginDay(int32 DayNumber)
{
    EndDay();
    Day = DayNumber;
    bContactedNineToday = false;
    bDaySixThanksPending = Day == 6 && bHeardDayFiveRadio && bPromisedSevenHelp && !bSevenLost;
    BeginRinging();
    if (IsEndingDay())
    {
        GetWorld()->GetTimerManager().SetTimer(FinalCallTimer, this, &UDGStory::MissFinalCall,
            FMath::Max(1.f, GetDefault<UDGStorySettings>()->FinalCallTimeout), false);
    }
}

void UDGStory::BeginRinging()
{
    CloseDial();
    bRinging = true;
    PlayRing();
    GetWorld()->GetTimerManager().SetTimer(RingTimer, this, &UDGStory::PlayRing, 3.2f, true);
}

void UDGStory::EndDay()
{
    GetWorld()->GetTimerManager().ClearTimer(RingTimer);
    GetWorld()->GetTimerManager().ClearTimer(NeighborCallTimer);
    GetWorld()->GetTimerManager().ClearTimer(FinalCallTimer);
    GetWorld()->GetTimerManager().ClearTimer(ArrivalTimer);
    bRinging = false;
    ActiveLines.Reset();
    LineIndex = INDEX_NONE;
    bRadio = false;
    CloseDial();
    FollowUp = EFollowUp::None;
}

bool UDGStory::IsFirstNeighborCallRequired() const
{
    return Day == 1 && bBriefingComplete && !bNeighborIntroAnswered
        && !GetDefault<UDGStorySettings>()->NeighborIntro.Lines.IsEmpty();
}

bool UDGStory::CanContactNeighbor() const
{
    return !bRinging && !IsOpen() && bBriefingComplete && !IsFirstNeighborCallRequired()
        && !bWaitingForArrival && !bEndingFinished && (!IsEndingDay() || bFinalCallMissed);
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
    bKnowsSevenNumber |= IsOpen() && GetLine().bRevealsSevenNumber;
    ++DisplayRevision;
    FollowUp = EFollowUp::None;
}

const TCHAR* UDGStory::GetSevenNumber()
{
    return SevenNumber;
}

void UDGStory::AnswerCall()
{
    if (!bRinging || IsOpen())
    {
        return;
    }
    bRinging = false;
    GetWorld()->GetTimerManager().ClearTimer(RingTimer);
    if (IsEndingDay())
    {
        GetWorld()->GetTimerManager().ClearTimer(FinalCallTimer);
        OpenProgram({Day, {
            {TEXT("작전관"), TEXT("8호, 잘 받았네. 잠깐만 연결을 유지하게.")},
            {TEXT("통신기"), TEXT("길게 이어지는 신호음이 들린다. 마지막으로 무슨 생각을 했는지 기억나지 않는다.")}
        }}, false);
        FollowUp = EFollowUp::MemoryBriefing;
        return;
    }
    if (bDaySixThanksPending)
    {
        bDaySixThanksPending = false;
        bDaySixThanksReceived = true;
        SevenContactDays.Add(Day);
        OpenProgram({Day, {
            {TEXT("7호 등대"), TEXT("8호, 괜찮아요? 어젯밤 그쪽으로 괴수들이 더 몰리는 게 보였어요.")},
            {TEXT("플레이어"), TEXT("버텼습니다. 그쪽은요?")},
            {TEXT("7호 등대"), TEXT("저도 무사해요. 8호가 도와준 덕분에 수리에 쓸 에너지가 남아서, 그걸로 무기를 강화했어요.")},
            {TEXT("7호 등대"), TEXT("오늘 밤은 저도 버틸 수 있을 것 같아요. 이제 그쪽 등불은 다시 낮춰도 돼요. 정말 고마워요, 8호.")},
            {TEXT("통신기"), TEXT("7호와의 교신이 끝났다.")}
        }}, false);
        FollowUp = EFollowUp::DaySixOfficer;
        return;
    }
    if (Day == 6)
    {
        bDaySixOfficerAnswered = true;
        FDGStoryProgram Briefing{Day, {}};
        if (bDaySixThanksReceived)
        {
            Briefing.Lines.Add({TEXT("작전관"), TEXT("8호, 방금 누구랑 교신했나? 나보다 먼저 전화를 건 사람이 있다니.")});
        }
        if (bSevenLost)
        {
            Briefing.Lines.Add({TEXT("작전관"), TEXT("8호, 어젯밤 7호 등대가 무너졌네. 그쪽으로 가던 괴수들이 이제 자네 등불을 보고 몰려올 거야. 오늘 밤은 평소보다 더 많이 올 테니 대비하게.")});
        }
        Briefing.Lines.Append({
            {TEXT("작전관"), TEXT("이제 얼마 안 남았네. 8일차 아침에는 내가 걸 테니 꼭 받게.")},
            {TEXT("플레이어"), TEXT("갑자기 새삼스럽게 왜 그러십니까?")},
            {TEXT("작전관"), TEXT("그, 그야… 안 받으면 데리러 가지 않을 거니까. 꼭 받게. 이만 끊지.")},
            {TEXT("통신기"), TEXT("신호가 끊겼다.")}
        });
        OpenProgram(Briefing, false);
        return;
    }
    if (IsFirstNeighborCallRequired())
    {
        bNeighborIntroAnswered = true;
        SevenContactDays.Add(Day);
        OpenProgram(GetDefault<UDGStorySettings>()->NeighborIntro, false);
        return;
    }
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
        OpenProgram({Day, {{TEXT("통신기"), TEXT("작전실에서 정기 수신을 확인한다. 새로 전달된 지시는 없다.")}}}, false);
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
    if (Day != 5)
    {
        Broadcast.Lines.Add({TEXT("라디오 · 연안 기상"), Forecast});
    }
    OpenProgram(Broadcast, true);
    if (Day == 1)
    {
        PlayStoryCue(*this, true);
    }
}

void UDGStory::OpenDial()
{
    if (CanContactNeighbor())
    {
        DialNumber.Reset();
        DialError = EDialError::None;
        bDialOpen = true;
    }
}

void UDGStory::CloseDial()
{
    bDialOpen = false;
    DialNumber.Reset();
    DialError = EDialError::None;
}

void UDGStory::EnterDialDigit(int32 Digit)
{
    if (bDialOpen && DialNumber.Len() < 4 && Digit >= 0 && Digit <= 9)
    {
        DialNumber.AppendChar(static_cast<TCHAR>('0' + Digit));
        DialError = EDialError::None;
    }
}

void UDGStory::EraseDialDigit()
{
    if (bDialOpen && !DialNumber.IsEmpty())
    {
        DialNumber = DialNumber.LeftChop(1);
        DialError = EDialError::None;
    }
}

void UDGStory::SubmitDial()
{
    if (!bDialOpen || !CanContactNeighbor())
    {
        return;
    }
    if (DialNumber.Len() != 4)
    {
        DialError = EDialError::Incomplete;
        return;
    }
    const bool bCallSeven = DialNumber == SevenNumber;
    if (!bCallSeven && DialNumber != NineNumber)
    {
        DialError = DialNumber == EightNumber ? EDialError::OwnNumber : EDialError::UnknownNumber;
        return;
    }
    CloseDial();
    ContactNeighbor(bCallSeven);
}

const TCHAR* UDGStory::GetDialMessage(bool bKorean) const
{
    switch (DialError)
    {
    case EDialError::Incomplete:
        return bKorean ? TEXT("번호 네 자리를 입력하세요.") : TEXT("Enter four digits.");
    case EDialError::OwnNumber:
        return bKorean ? TEXT("현재 등대의 번호입니다.") : TEXT("This is your own number.");
    case EDialError::UnknownNumber:
        return bKorean ? TEXT("알 수 없는 번호입니다.") : TEXT("Unknown number.");
    default:
        return TEXT("");
    }
}

void UDGStory::ContactNeighbor(bool bCallSeven)
{
    const bool bAlreadyContacted = bCallSeven ? !bSevenLost && SevenContactDays.Contains(Day) : bContactedNineToday;
    if (Day != 6 && bAlreadyContacted)
    {
        OpenProgram({Day, {{TEXT("통신기"), TEXT("받지 않는다. 자는 듯하다.")}}}, false);
        return;
    }
    if (IsEndingDay() && bCallSeven)
    {
        if (bSevenLost)
        {
            OpenProgram({Day, {{TEXT("통신기"), TEXT("7호 등대는 응답하지 않는다.")}}}, false);
        }
        else if (bSevenAgreed)
        {
            OpenProgram({Day, {{TEXT("7호 등대"), TEXT("8호, 저도 연락을 안 받았어요. 아직 다 기억나요. 이제 헬기가 오는지 기다려 봐요.")}}}, false);
        }
        else
        {
            OpenProgram({Day, {{TEXT("7호 등대"), TEXT("여기는 7호 등대입니다. 처음 듣는 목소리네요. 그쪽은 누구신가요?")}}}, false);
        }
        FollowUp = EFollowUp::Arrival;
        return;
    }

    const TArray<FDGStoryProgram>& Programs = GetDefault<UDGStorySettings>()->NeighborCalls;
    if (bCallSeven)
    {
        if (bSevenLost)
        {
            OpenProgram({Day, {{TEXT("통신기"), TEXT("7호 등대를 호출했지만 응답이 없다.")}}}, false);
            return;
        }
        SevenContactDays.Add(Day);
        if (Day == 6 && bDaySixOfficerAnswered && bHeardDayFiveRadio && !bEscapeDiscussed)
        {
            OpenEscapeConversation();
            return;
        }
        if (Day == 5 && bSevenHelpDecided)
        {
            OpenProgram({Day, {{TEXT("7호 등대"), TEXT("8호, 들려요. 해가 지기 전에 준비를 마쳐야겠어요. 내일 봐요.")}}}, false);
            return;
        }
        const FDGStoryProgram* DailyCall = GetDefault<UDGStorySettings>()->SevenDailyCalls.FindByPredicate(
            [this](const FDGStoryProgram& Entry) { return Entry.Day == Day && !Entry.Lines.IsEmpty(); });
        if (DailyCall)
        {
            OpenProgram(*DailyCall, false);
            return;
        }
    }
    const int32 Contact = bCallSeven ? 0 : 1;
    if (Programs.IsValidIndex(Contact) && Programs[Contact].Day <= Day && !Programs[Contact].Lines.IsEmpty())
    {
        bContactedNineToday |= !bCallSeven;
        OpenProgram(Programs[Contact], false);
    }
    else
    {
        OpenProgram({Day, {{TEXT("통신기"), TEXT("응답이 없다.")}}}, false);
    }
}

bool UDGStory::ChooseSevenHelp(int32 Slot)
{
    if (!IsSevenHelpChoiceOpen() || (Slot != 0 && Slot != 1))
    {
        return false;
    }
    bSevenHelpDecided = true;
    bPromisedSevenHelp = Slot == 0;
    FDGStoryProgram Reply{Day, {}};
    Reply.Lines = bPromisedSevenHelp
        ? TArray<FDGStoryLine>{{TEXT("플레이어"), TEXT("오늘 밤은 제 등불을 더 밝힐게요. 괴수들을 이쪽으로 끌어볼게요.")},
            {TEXT("7호 등대"), TEXT("고마워요, 8호. 그쪽도 위험해질 테니 꼭 조심해요.")}}
        : TArray<FDGStoryLine>{{TEXT("플레이어"), TEXT("저도 걱정입니다. 날이 밝으면 다시 연락해요.")},
            {TEXT("7호 등대"), TEXT("네. 내일도 서로 목소리를 들을 수 있으면 좋겠어요.")}};
    Reply.Lines.Add({TEXT("통신기"), TEXT("교신을 마쳤다.")});
    OpenProgram(Reply, false);
    return true;
}

void UDGStory::OpenEscapeConversation()
{
    bEscapeDiscussed = true;
    bSevenAgreed = true;
    for (int32 ContactDay = 1; ContactDay <= 6; ++ContactDay)
    {
        bSevenAgreed &= SevenContactDays.Contains(ContactDay);
    }
    OpenProgram({Day, {
        {TEXT("플레이어"), TEXT("뭔가 수상해요. 어제 라디오에서 누가 등대를 작년부터 봤는데 사람을 데리러 온 헬기는 없고 물건만 떨어뜨렸다고 했어요. 그러자 방송이 갑자기 끊겼습니다.")},
        {TEXT("7호 등대"), TEXT("저도 6호랑 얘기해 봤어요. 그쪽도 이름뿐 아니라 등대에 오기 전 일은 하나도 기억하지 못한대요. 우리랑 똑같아요.")},
        {TEXT("플레이어"), TEXT("8일차 아침엔 우리 둘 다 작전관 전화를 받지 맙시다. 확인하러 오는 헬기가 있다면, 그 헬기에 운명을 걸어 보는 겁니다.")},
        {TEXT("7호 등대"), bSevenAgreed
            ? TEXT("매일 연락해 준 사람이니까 믿을게요. 저도 받지 않겠어요. 그날 아침에 다시 연락해요.")
            : TEXT("미안해요, 8호. 아직 그 정도로 당신을 믿을 수는 없어요. 저는 작전관 전화를 받을래요.")},
        {TEXT("통신기"), TEXT("교신을 마쳤다.")}
    }}, false);
}

void UDGStory::MissFinalCall()
{
    GetWorld()->GetTimerManager().ClearTimer(RingTimer);
    bRinging = false;
    bFinalCallMissed = true;
}

void UDGStory::StartArrival()
{
    bWaitingForArrival = true;
    PlayArrivalCue(*this);
    GetWorld()->GetTimerManager().SetTimer(ArrivalTimer, this, &UDGStory::ShowDoorChoice, 5.5f, false);
}

void UDGStory::ShowDoorChoice()
{
    OpenProgram({Day, {{TEXT("문 앞"), TEXT("헬기 소리가 가까워진 뒤, 발소리가 복도를 지나 문 앞에서 멈춘다. 잠시 후 문을 두드리는 소리가 들린다."), false, true}}}, false);
}

bool UDGStory::ChooseDoor(int32 Slot)
{
    if (!IsDoorChoiceOpen() || (Slot != 0 && Slot != 1))
    {
        return false;
    }
    if (Slot == 1)
    {
        OpenProgram({Day, {
            {TEXT("문 앞"), TEXT("문을 열어 주자, 방문자가 점검하러 왔다고 말한다. 잠시 뒤 통신기에서 길고 익숙한 신호음이 울린다.")},
            {TEXT("통신기"), TEXT("7호의 교신도 조용해진다. 두 사람 모두 지난 일주일을 잊는다.")}
        }}, false);
        FollowUp = EFollowUp::MemoryBriefing;
        return true;
    }

    FDGStoryProgram Escape{Day, {
        {TEXT("문 앞"), TEXT("문이 열리는 순간 방문자를 기습한다. 그의 제복으로 갈아입은 뒤, 보급 헬기를 탈취한다.")}
    }};
    if (bSevenLost)
    {
        Escape.Lines.Add({TEXT("바다"), TEXT("8호는 헬기를 띄워 곧장 육지로 향했다. 불이 꺼진 7호는 점점 멀어졌다.")});
        Escape.Lines.Add({TEXT("플레이어"), TEXT("어쩔 수 없었어. 그날 밤엔 나도 내 등대를 지켜야 했으니까.")});
        Escape.Lines.Add({TEXT("육지"), TEXT("상륙한 뒤에도 8호는 같은 말을 되뇌었다. 그날 밤을 떠올릴 때마다 조금씩 더 오래. 탈출 엔딩.")});
    }
    else if (bSevenAgreed)
    {
        Escape.Lines.Add({TEXT("7호 등대"), TEXT("설마 당신이 8호예요? 생각보다 더 잘생겼네요. 이렇게 얼굴 보고 인사하니까 이상하다. 반가워요, 8호.")});
        Escape.Lines.Add({TEXT("육지"), TEXT("두 사람은 바다를 건너 상륙했다. 혹시 모를 추적을 피해 외딴 산골 마을로 들어갔다.")});
        Escape.Lines.Add({TEXT("산골 마을"), TEXT("그곳에서 두 사람은 함께 살아갔다. 탈출 엔딩.")});
    }
    else
    {
        Escape.Lines.Add({TEXT("7호 등대"), TEXT("누구신가요? 저는 이 등대를 지켜야 하는데요. 작전관님께 다시 연락해서 물어볼게요. 먼저 가세요.")});
        Escape.Lines.Add({TEXT("바다"), TEXT("7호는 등대에 남고, 8호는 혼자 바다를 건넜다.")});
        Escape.Lines.Add({TEXT("육지"), TEXT("뒤쫓아 올까 걱정했지만 아무도 오지 않았다. 비어 버린 등대부터 다시 채워야 했으니, 추적에 보낼 사람까지는 없었던 걸지도 모른다. 탈출 엔딩.")});
    }
    OpenProgram(Escape, false);
    FollowUp = EFollowUp::FinishEnding;
    return true;
}

void UDGStory::BeginMemoryEnding()
{
    bMemoryReset = true;
    const FDGStoryProgram* FirstCall = GetDefault<UDGStorySettings>()->Calls.FindByPredicate(
        [](const FDGStoryProgram& Program) { return Program.Day == 1; });
    FDGStoryProgram Again = FirstCall ? *FirstCall : FDGStoryProgram{};
    Again.Lines.Add({TEXT("1일차"), TEXT("등대 근무 첫날이 다시 시작된다. 순환 엔딩.")});
    OpenProgram(Again, false);
    FollowUp = EFollowUp::FinishEnding;
}

void UDGStory::Advance()
{
    if (!IsOpen() || IsSevenHelpChoiceOpen() || IsDoorChoiceOpen())
    {
        return;
    }
    ++LineIndex;
    ++DisplayRevision;
    if (ActiveLines.IsValidIndex(LineIndex))
    {
        bKnowsSevenNumber |= GetLine().bRevealsSevenNumber;
        return;
    }
    if (IsFirstBriefingRequired() && !bRadio)
    {
        bBriefingComplete = true;
        if (IsFirstNeighborCallRequired())
        {
            GetWorld()->GetTimerManager().SetTimer(NeighborCallTimer, this, &UDGStory::BeginRinging,
                FMath::Max(0.1f, GetDefault<UDGStorySettings>()->NeighborIntroDelay), false);
        }
    }
    if (Day == 5 && bRadio)
    {
        bHeardDayFiveRadio = true;
    }
    const EFollowUp Next = FollowUp;
    FollowUp = EFollowUp::None;
    ActiveLines.Reset();
    LineIndex = INDEX_NONE;
    bRadio = false;
    switch (Next)
    {
    case EFollowUp::DaySixOfficer:
        BeginRinging();
        break;
    case EFollowUp::Arrival:
        StartArrival();
        break;
    case EFollowUp::MemoryBriefing:
        BeginMemoryEnding();
        break;
    case EFollowUp::FinishEnding:
        bEndingFinished = true;
        break;
    default:
        break;
    }
}
