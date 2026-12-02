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
            {TEXT("작전관"), TEXT("여기는 작전실. 8호 등대, 들리나? 자네 임무를 담당하는 작전관이다. 작전관님이라고 부르면 돼. 맡게 될 임무를 다시 짚어 주지."), TEXT("Operations Officer"), TEXT("Operations to Lighthouse No. 8. Do you read me? I'm the officer in charge of your assignment. Call me Operations Officer. Let me run through your orders again.")},
            {TEXT("작전관"), TEXT("원래 두 명이 맡는 자리야. 군에 인력이 모자라 이번에는 자네 한 명만 8호 등대에 배치됐네."), TEXT("Operations Officer"), TEXT("This post normally takes two people. We're short on personnel, so you're the only one assigned to No. 8 this time.")},
            {TEXT("작전관"), TEXT("일주일 뒤에는 자네와 교대할 인원을 보내겠네. 그때까지 등대를 맡아 주게."), TEXT("Operations Officer"), TEXT("We'll send someone to relieve you in a week. Until then, the lighthouse is yours to look after.")},
            {TEXT("작전관"), TEXT("매일 밤 바다괴수들이 등대로 몰려온다. 놈들한테서 등대를 지키는 게 자네 임무야. 놈들은 야행성이고 빛을 따라가는 습성이 있네. 낮에는 잠잠하지만, 해가 지면 등불을 보고 몰려오지."), TEXT("Operations Officer"), TEXT("Every night, sea monsters swarm the lighthouse. Your job is to hold them off. They're nocturnal and drawn to light. It's quiet during the day, but once the sun sets, they head straight for the beacon.")},
            {TEXT("작전관"), TEXT("놈들 중 일부는 죽을 때 특수한 ‘에너지’를 뿜어내네. 등대가 그걸 흡수해서 저장하지. 날이 밝으면 모인 에너지로 수리 콘솔에서 등대를 고치거나 작업대에서 무기를 강화하게."), TEXT("Operations Officer"), TEXT("Some of them release a special kind of energy when they die. The lighthouse absorbs and stores it. In the morning, use it at the repair console to fix the tower or at the workbench to upgrade your weapon.")},
            {TEXT("플레이어"), TEXT("작전관님, 탄약은 어디서 보급받습니까?"), TEXT("Keeper"), TEXT("Where do I get ammunition, sir?")},
            {TEXT("작전관"), TEXT("탄약? 그게 뭔가? 그게 ‘행운의 신’의 축복보다 강한 건가?"), TEXT("Operations Officer"), TEXT("Ammunition? What's that? Is it stronger than the blessing of the God of Luck?")},
            {TEXT("작전관"), TEXT("…자네, 정말 설명을 들은 거 맞나? 잘 듣게. 재장전하면 주사위 눈으로 장탄수가 정해지고, 장전한 탄환마다 주사위를 한 번씩 더 굴린다."), TEXT("Operations Officer"), TEXT("...Are you sure you were briefed? Listen carefully. When you reload, a die roll sets your magazine size. Then you roll again for each round you load.")},
            {TEXT("작전관"), TEXT("그 눈이 탄환의 위력과 효과를 정해. 화면 오른쪽 아래 금색 주사위가 다음 탄이야. 적을 쓰러뜨려 얻는 액세서리로 특정 눈을 강화할 수도 있네."), TEXT("Operations Officer"), TEXT("That roll determines the round's power and effects. The gold die in the lower right shows your next round. Accessories you earn by defeating enemies can enhance specific die faces.")},
            {TEXT("작전관"), TEXT("준비가 끝나면 침대에서 쉬게. 해가 지면 난간에서 방어를 시작한다. 미안하지만 지금 바빠서 이만 끊겠네."), TEXT("Operations Officer"), TEXT("When you're ready, get some rest. At sunset, take up your position on the balcony. I've got work to get back to. Operations out.")},
            {TEXT("통신기"), TEXT("신호가 끊겼다."), TEXT("Communicator"), TEXT("The signal cuts out.")}
        }},
        {2, {
            {TEXT("작전관"), TEXT("여기는 작전실. 첫날 임무는 어땠나?"), TEXT("Operations Officer"), TEXT("Operations here. How did your first night go?")},
            {TEXT("플레이어"), TEXT("등대는 지켰습니다. 큰 놈을 쫒아냈더니 다른 놈들도 물러갔고요."), TEXT("Keeper"), TEXT("The lighthouse is still standing. Once I drove off the big one, the rest pulled back.")},
            {TEXT("작전관"), TEXT("수고했네. 밤새 에너지가 좀 쌓였을 걸세. 작업대에서 무기를 강화하거나 수리 콘솔로 등대를 고쳐 보게."), TEXT("Operations Officer"), TEXT("Good work. You should have some energy stored up by now. Try upgrading your weapon at the workbench or repairing the lighthouse at the console.")},
            {TEXT("플레이어"), TEXT("작전관님, 그 에너지라는 건 정확히 뭡니까?"), TEXT("Keeper"), TEXT("Sir, what exactly is that energy?")},
            {TEXT("작전관"), TEXT("나도 모르네. 그건 내 권한으로도 열람할 수 없는 기밀이야."), TEXT("Operations Officer"), TEXT("I don't know either. It's classified above my clearance.")},
            {TEXT("작전관"), TEXT("군에 오래 있으면서 배운 게 하나 있네. 기밀 사항은 모를수록 좋다."), TEXT("Operations Officer"), TEXT("If a long career in the military has taught me anything, it's this: the less you know about classified matters, the better.")},
            {TEXT("통신기"), TEXT("신호가 끊겼다."), TEXT("Communicator"), TEXT("The signal cuts out.")}
        }}
    };
    NeighborIntro = {1, {
        {TEXT("통신기"), TEXT("잡음 너머로 낯선 여성의 목소리가 들린다."), TEXT("Communicator"), TEXT("An unfamiliar woman's voice comes through the static.")},
        {TEXT("7호 등대"), TEXT("8호 등대, 들리세요? 여기는 7호예요. 방금 작전실과 교신을 끝낸 것 같아서 연락했어요."), TEXT("Lighthouse No. 7"), TEXT("Lighthouse No. 8, do you read me? This is No. 7. It sounded like you'd just finished talking to Operations, so I thought I'd call.")},
        {TEXT("플레이어"), TEXT("잘 들립니다. 그쪽도 밤마다 습격을 받습니까?"), TEXT("Keeper"), TEXT("Loud and clear. Do you get attacked every night too?")},
        {TEXT("7호 등대"), FString::Printf(TEXT("네. 밤에 가까운 불빛이 하나 보이면 제 쪽일 거예요. 제 통신 번호는 %s예요. 건너편 9호는 %s고요."), SevenNumber, NineNumber), TEXT("Lighthouse No. 7"), FString::Printf(TEXT("We do. If you see a light nearby at night, that's probably me. My number is %s. No. 9, on the other side, is %s."), SevenNumber, NineNumber), false, false, true},
        {TEXT("통신기"), TEXT("교신을 마쳤다."), TEXT("Communicator"), TEXT("The call ends.")}
    }};
    NeighborCalls = {
        {1, {
            {TEXT("플레이어"), TEXT("7호 등대, 들립니까? 여기는 8호 등대입니다."), TEXT("Keeper"), TEXT("Lighthouse No. 7, do you read me? This is No. 8.")},
            {TEXT("7호 등대"), TEXT("잘 들립니다. 밤에 바다를 보면 불빛들이 줄지어 보일 겁니다. 그중 바로 옆 불빛이 제 쪽이에요."), TEXT("Lighthouse No. 7"), TEXT("Loud and clear. Look out to sea at night and you'll see the lights in a row. The one right next to you is mine.")},
            {TEXT("플레이어"), TEXT("그쪽도 밤마다 습격을 받습니까?"), TEXT("Keeper"), TEXT("Do you get attacked every night too?")},
            {TEXT("7호 등대"), TEXT("네. 해가 지기 전에 창과 난간을 한 번씩 확인해 둡니다. 날이 밝으면 또 연락하세요."), TEXT("Lighthouse No. 7"), TEXT("Yes. I check the windows and railings before sundown. Give me another call when it's light out.")},
            {TEXT("통신기"), TEXT("교신을 마쳤다."), TEXT("Communicator"), TEXT("The call ends.")}
        }},
        {1, {
            {TEXT("플레이어"), TEXT("9호 등대, 여기는 8호입니다. 수신 상태 확인 부탁합니다."), TEXT("Keeper"), TEXT("Lighthouse No. 9, this is No. 8. Radio check.")},
            {TEXT("통신기"), TEXT("잠시 뒤 낮은 남성의 목소리가 응답한다."), TEXT("Communicator"), TEXT("After a moment, a man with a deep voice answers.")},
            {TEXT("9호 등대"), TEXT("수신 양호. 낮이라 채널이 조용하군요. 필요한 게 있으면 이 주파수로 부르세요."), TEXT("Lighthouse No. 9"), TEXT("Loud and clear. The channel's quiet during the day. If you need anything, call me on this frequency.")},
            {TEXT("플레이어"), TEXT("알겠습니다. 해가 지기 전에 다시 준비해야겠네요."), TEXT("Keeper"), TEXT("Understood. I'd better get ready before sundown.")},
            {TEXT("통신기"), TEXT("교신을 마쳤다."), TEXT("Communicator"), TEXT("The call ends.")}
        }}
    };
    SevenDailyCalls = {
        {2, {
            {TEXT("7호 등대"), TEXT("8호 쪽, 좋은 아침이에요. 그러고 보니 이름이 뭐예요?"), TEXT("Lighthouse No. 7"), TEXT("Morning, No. 8. Come to think of it, what's your name?")},
            {TEXT("플레이어"), TEXT("이름이요? 이상하네요. 기억이 안 납니다."), TEXT("Keeper"), TEXT("My name? That's strange. I can't remember.")},
            {TEXT("7호 등대"), TEXT("자기 이름도 잊어요? 그럼 제 이름부터 알려드릴게요. 저는… 잠깐, 저도 생각이 안 나네요."), TEXT("Lighthouse No. 7"), TEXT("You forgot your own name? All right, I'll go first. I'm... Wait. I can't remember mine either.")},
            {TEXT("7호 등대"), TEXT("첫날이 좀 힘들어서 그런가 봐요. 뭐, 기억날 때까지 그냥 8호라고 부를게요. 오늘도 힘내요, 8호."), TEXT("Lighthouse No. 7"), TEXT("Must be the first night getting to us. I'll just call you No. 8 until you remember. Hang in there, No. 8.")},
            {TEXT("플레이어"), TEXT("그런데 첫날에 제 등대 통신 번호는 어떻게 알았어요?"), TEXT("Keeper"), TEXT("How did you know my lighthouse's number on the first day, anyway?")},
            {TEXT("7호 등대"), FString::Printf(TEXT("여기 통신기가 붙어 있는 벽에 메모가 있었어요. ‘8호와 교신할 때는 %s로 걸 것’이라고 적혀 있었죠."), EightNumber), TEXT("Lighthouse No. 7"), FString::Printf(TEXT("There was a note on the wall next to the communicator. It said, 'To reach No. 8, dial %s.'"), EightNumber)},
            {TEXT("통신기"), TEXT("교신을 마쳤다."), TEXT("Communicator"), TEXT("The call ends.")}
        }},
        {3, {
            {TEXT("7호 등대"), TEXT("8호, 교대하면 우리도 같은 곳으로 복귀하겠죠? 그때는 얼굴 보고 인사할 수 있겠네요."), TEXT("Lighthouse No. 7"), TEXT("No. 8, when our relief gets here, we'll probably head back to the same place, right? We could finally meet in person.")},
            {TEXT("플레이어"), TEXT("그러면 좋겠네요. 돌아가면 제일 먼저 뭘 하고 싶어요?"), TEXT("Keeper"), TEXT("I'd like that. What's the first thing you'd do when you get back?")},
            {TEXT("7호 등대"), TEXT("따뜻한 빵이 먹고 싶어요. 여기 건빵은 며칠을 먹어도 맛이 그대로네요."), TEXT("Lighthouse No. 7"), TEXT("I'd get some warm bread. The hardtack here tastes just as stale on the third day as it does on the first.")},
            {TEXT("통신기"), TEXT("잠깐 더 이야기를 나누고 교신을 마쳤다."), TEXT("Communicator"), TEXT("You talk a little longer, then hang up.")}
        }},
        {4, {
            {TEXT("7호 등대"), TEXT("8호, 요 며칠 괴수들이 점점 많이 오는 것 같지 않아요? 그쪽 상황은 어때요?"), TEXT("Lighthouse No. 7"), TEXT("No. 8, does it feel like there've been more monsters these last few nights? How are things on your end?")},
            {TEXT("플레이어"), TEXT("여기도 그래요. 잠깐만 한눈을 팔아도 난간 아래에 가득합니다."), TEXT("Keeper"), TEXT("Same here. I look away for a second and they're all over the foot of the tower.")},
            {TEXT("7호 등대"), TEXT("저만 그렇게 느낀 게 아니었네요. 오늘 밤은 더 조심해야겠어요."), TEXT("Lighthouse No. 7"), TEXT("So it's not just me. We'd better be extra careful tonight.")},
            {TEXT("통신기"), TEXT("교신을 마쳤다."), TEXT("Communicator"), TEXT("The call ends.")}
        }},
        {5, {
            {TEXT("7호 등대"), TEXT("8호, 어젯밤은 진짜 위험했어요. 새벽까지 버틸 수 있을지 몰랐어요."), TEXT("Lighthouse No. 7"), TEXT("No. 8, last night was bad. I wasn't sure I'd make it to dawn.")},
            {TEXT("7호 등대"), TEXT("오늘 밤에도 그렇게 몰려오면… 또 버틸 수 있을까요?"), TEXT("Lighthouse No. 7"), TEXT("If they come in numbers like that again tonight... do you think I'll make it?"), true}
        }}
    };
    RadioPrograms = {
        {1, {{TEXT("라디오"), TEXT("‘비바람에도 끄떡없는 선원용 장화! 항구 잡화점에서 만나 보세요.’"), TEXT("Radio"), TEXT("'Deck boots that can weather any storm! Pick up a pair at your local harbor supply shop.'")},
             {TEXT("라디오"), TEXT("지직… 오래된 노래 한 곡이 흘러나온다."), TEXT("Radio"), TEXT("Crackle... An old song starts to play.")},
             {TEXT("플레이어"), TEXT("광고와 옛날 노래밖에 안 나온다."), TEXT("Keeper"), TEXT("Nothing but ads and old songs.")}}},
        {2, {{TEXT("라디오 · 진행자"), TEXT("‘오늘은 바닷속에 사는 생물들을 알아봅니다. 햇빛도 닿지 않는 깊은 바다에서 물고기들은 어떻게 먹이를 찾을까요?’"), TEXT("Radio · Host"), TEXT("'Today we're looking at life under the sea. How do fish find food in waters so deep that sunlight never reaches them?'")},
             {TEXT("라디오 · 초대 손님"), TEXT("‘스스로 빛을 내는 종류도 있습니다. 어떤 아귀는 머리 앞에 달린 빛으로 먹이를 가까이 불러들이죠.’"), TEXT("Radio · Guest"), TEXT("'Some make their own light. Certain anglerfish have a lure that dangles in front of their heads and draws prey close.'")},
             {TEXT("라디오 · 진행자"), TEXT("‘어두운 바다에서 불빛을 보고 다가갔더니, 그게 입 앞이었다는 거군요. 잠시 후에는 빛을 내는 오징어 이야기도 들어보죠.’"), TEXT("Radio · Host"), TEXT("'So you swim toward a light in the dark and end up right in front of its mouth. After the break, we'll talk about squid that make their own light.'")}}},
        {3, {{TEXT("라디오"), TEXT("‘항구로 돌아온 선원 여러분, 오늘도 수고하셨습니다.’"), TEXT("Radio"), TEXT("'To all the sailors back in harbor, thank you for another hard day's work.'")},
             {TEXT("라디오 · 공익 안내"), TEXT("‘아이를 키우는 일, 혼자 감당하지 마세요. 출산과 양육 지원은 가까운 행정소에서 안내해 드립니다. 다음 세대가 자랄 수 있도록 우리 모두의 관심을 부탁드립니다.’"), TEXT("Radio · Public Service Announcement"), TEXT("'You don't have to raise a family on your own. Ask your local government office about support for new parents and families. Together, we can help the next generation thrive.'")},
             {TEXT("라디오"), TEXT("진행자가 청취자의 신청곡을 소개한다."), TEXT("Radio"), TEXT("The host introduces a song requested by a listener.")}}},
        {5, {
            {TEXT("라디오 · 게스트"), TEXT("그런데 바다에 깔린 등대들에는 누가 있는 걸까요? 작년부터 매일 망원경으로 구경하는데, 등대마다 사람이 있는 것 같기는 해요. 그런데 헬기에서는 물건만 떨어뜨리더라고요."), TEXT("Radio · Guest"), TEXT("Who's out in all those lighthouses, anyway? I've been watching them through a telescope every day since last year. There seems to be someone in each tower, but the helicopters only ever drop off supplies.")},
            {TEXT("라디오"), TEXT("누군가 말을 끊는다. 의자가 밀리는 소리와 다급한 목소리가 뒤섞이다가 송신이 끊긴다."), TEXT("Radio"), TEXT("Someone cuts in. Chairs scrape and voices rise in alarm, then the transmission cuts out.")},
            {TEXT("라디오 · 안내"), TEXT("방송국 사정으로 오늘 방송을 종료합니다. 청취자 여러분의 양해를 바랍니다."), TEXT("Radio · Station Alert"), TEXT("Due to circumstances at the station, today's broadcast has ended. Thank you for your understanding.")}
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
            {TEXT("작전관"), TEXT("8호, 잘 받았네. 잠깐만 연결을 유지하게."), TEXT("Operations Officer"), TEXT("No. 8, good. You answered. Stay on the line a moment.")},
            {TEXT("통신기"), TEXT("길게 이어지는 신호음이 들린다. 마지막으로 무슨 생각을 했는지 기억나지 않는다."), TEXT("Communicator"), TEXT("A long tone sounds. You can't remember what you were just thinking about.")}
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
            {TEXT("7호 등대"), TEXT("8호, 괜찮아요? 어젯밤 그쪽으로 괴수들이 더 몰리는 게 보였어요."), TEXT("Lighthouse No. 7"), TEXT("No. 8, are you all right? I saw more monsters heading your way last night.")},
            {TEXT("플레이어"), TEXT("버텼습니다. 그쪽은요?"), TEXT("Keeper"), TEXT("I held out. How about you?")},
            {TEXT("7호 등대"), TEXT("저도 무사해요. 8호가 도와준 덕분에 수리에 쓸 에너지가 남아서, 그걸로 무기를 강화했어요."), TEXT("Lighthouse No. 7"), TEXT("I'm all right. Thanks to you, I had energy left over after repairs, so I upgraded my weapon.")},
            {TEXT("7호 등대"), TEXT("오늘 밤은 저도 버틸 수 있을 것 같아요. 이제 그쪽 등불은 다시 낮춰도 돼요. 정말 고마워요, 8호."), TEXT("Lighthouse No. 7"), TEXT("I think I can hold my own tonight. You can turn your beacon back down now. Thank you, No. 8. Really.")},
            {TEXT("통신기"), TEXT("7호와의 교신이 끝났다."), TEXT("Communicator"), TEXT("The call with No. 7 ends.")}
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
            Briefing.Lines.Add({TEXT("작전관"), TEXT("8호, 방금 누구랑 교신했나? 나보다 먼저 전화를 건 사람이 있다니."), TEXT("Operations Officer"), TEXT("No. 8, who were you just talking to? Someone beat me to the call, I see.")});
        }
        if (bSevenLost)
        {
            Briefing.Lines.Add({TEXT("작전관"), TEXT("8호, 어젯밤 7호 등대가 무너졌네. 그쪽으로 가던 괴수들이 이제 자네 등불을 보고 몰려올 거야. 오늘 밤은 평소보다 더 많이 올 테니 대비하게."), TEXT("Operations Officer"), TEXT("No. 8, Lighthouse No. 7 went down last night. The creatures that were headed there will follow your beacon now. Expect more than usual tonight.")});
        }
        Briefing.Lines.Append({
            {TEXT("작전관"), TEXT("이제 얼마 안 남았네. 8일차 아침에는 내가 걸 테니 꼭 받게."), TEXT("Operations Officer"), TEXT("You're nearly done. I'll call on the morning of day eight. Make sure you answer.")},
            {TEXT("플레이어"), TEXT("갑자기 새삼스럽게 왜 그러십니까?"), TEXT("Keeper"), TEXT("Why the sudden reminder, sir?")},
            {TEXT("작전관"), TEXT("그, 그야… 안 받으면 데리러 가지 않을 거니까. 꼭 받게. 이만 끊지."), TEXT("Operations Officer"), TEXT("W-well... if you don't answer, we won't come for you. Pick up, all right? Operations out.")},
            {TEXT("통신기"), TEXT("신호가 끊겼다."), TEXT("Communicator"), TEXT("The signal cuts out.")}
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
        OpenProgram({Day, {{TEXT("통신기"), TEXT("작전실에서 정기 수신을 확인한다. 새로 전달된 지시는 없다."), TEXT("Communicator"), TEXT("Operations runs a routine radio check. There are no new orders.")}}}, false);
    }
}

void UDGStory::TuneRadio(const TCHAR* Forecast, const TCHAR* EnglishForecast)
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
        : FDGStoryProgram{Day, {{TEXT("라디오"), FString::Printf(TEXT("‘등대 근무 %d일차. 오늘의 연안 방송을 시작합니다.’"), Day), TEXT("Radio"), FString::Printf(TEXT("'Lighthouse duty, day %d. You're tuned to today's coastal broadcast.'"), Day)},
            {TEXT("라디오"), TEXT("멀리서 음악이 들리다가 잡음에 묻힌다."), TEXT("Radio"), TEXT("Distant music fades into static.")}}};
    if (Day != 5)
    {
        Broadcast.Lines.Add({TEXT("라디오 · 연안 기상"), Forecast, TEXT("Radio · Coastal Forecast"),
            EnglishForecast ? EnglishForecast : TEXT("")});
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
        OpenProgram({Day, {{TEXT("통신기"), TEXT("받지 않는다. 자는 듯하다."), TEXT("Communicator"), TEXT("No answer. They seem to be asleep.")}}}, false);
        return;
    }
    if (IsEndingDay() && bCallSeven)
    {
        if (bSevenLost)
        {
            OpenProgram({Day, {{TEXT("통신기"), TEXT("7호 등대는 응답하지 않는다."), TEXT("Communicator"), TEXT("Lighthouse No. 7 doesn't answer.")}}}, false);
        }
        else if (bSevenAgreed)
        {
            OpenProgram({Day, {{TEXT("7호 등대"), TEXT("8호, 저도 연락을 안 받았어요. 아직 다 기억나요. 이제 헬기가 오는지 기다려 봐요."), TEXT("Lighthouse No. 7"), TEXT("No. 8, I didn't answer either. I still remember everything. Let's wait and see if the helicopter comes.")}}}, false);
        }
        else
        {
            OpenProgram({Day, {{TEXT("7호 등대"), TEXT("여기는 7호 등대입니다. 처음 듣는 목소리네요. 그쪽은 누구신가요?"), TEXT("Lighthouse No. 7"), TEXT("This is Lighthouse No. 7. I don't recognize your voice. Who is this?")}}}, false);
        }
        FollowUp = EFollowUp::Arrival;
        return;
    }

    const TArray<FDGStoryProgram>& Programs = GetDefault<UDGStorySettings>()->NeighborCalls;
    if (bCallSeven)
    {
        if (bSevenLost)
        {
            OpenProgram({Day, {{TEXT("통신기"), TEXT("7호 등대를 호출했지만 응답이 없다."), TEXT("Communicator"), TEXT("You call Lighthouse No. 7, but no one answers.")}}}, false);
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
            OpenProgram({Day, {{TEXT("7호 등대"), TEXT("8호, 들려요. 해가 지기 전에 준비를 마쳐야겠어요. 내일 봐요."), TEXT("Lighthouse No. 7"), TEXT("I hear you, No. 8. I've got to finish getting ready before sundown. Talk tomorrow.")}}}, false);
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
        OpenProgram({Day, {{TEXT("통신기"), TEXT("응답이 없다."), TEXT("Communicator"), TEXT("No answer.")}}}, false);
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
        ? TArray<FDGStoryLine>{{TEXT("플레이어"), TEXT("오늘 밤은 제 등불을 더 밝힐게요. 괴수들을 이쪽으로 끌어볼게요."), TEXT("Keeper"), TEXT("I'll turn my beacon up tonight. See if I can draw some of the monsters over here.")},
            {TEXT("7호 등대"), TEXT("고마워요, 8호. 그쪽도 위험해질 테니 꼭 조심해요."), TEXT("Lighthouse No. 7"), TEXT("Thank you, No. 8. It'll be more dangerous for you too, so please be careful.")}}
        : TArray<FDGStoryLine>{{TEXT("플레이어"), TEXT("저도 걱정입니다. 날이 밝으면 다시 연락해요."), TEXT("Keeper"), TEXT("I'm worried too. Let's talk again when it's light.")},
            {TEXT("7호 등대"), TEXT("네. 내일도 서로 목소리를 들을 수 있으면 좋겠어요."), TEXT("Lighthouse No. 7"), TEXT("All right. I hope we get to hear each other's voices again tomorrow.")}};
    Reply.Lines.Add({TEXT("통신기"), TEXT("교신을 마쳤다."), TEXT("Communicator"), TEXT("The call ends.")});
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
        {TEXT("플레이어"), TEXT("뭔가 수상해요. 어제 라디오에서 누가 등대를 작년부터 봤는데 사람을 데리러 온 헬기는 없고 물건만 떨어뜨렸다고 했어요. 그러자 방송이 갑자기 끊겼습니다."), TEXT("Keeper"), TEXT("Something's wrong. Yesterday on the radio, someone said they'd been watching the lighthouses since last year. The helicopters only dropped supplies. They never picked anyone up. Then the broadcast cut out.")},
        {TEXT("7호 등대"), TEXT("저도 6호랑 얘기해 봤어요. 그쪽도 이름뿐 아니라 등대에 오기 전 일은 하나도 기억하지 못한대요. 우리랑 똑같아요."), TEXT("Lighthouse No. 7"), TEXT("I talked to No. 6, too. They can't remember their name or anything before coming to the lighthouse. Just like us.")},
        {TEXT("플레이어"), TEXT("8일차 아침엔 우리 둘 다 작전관 전화를 받지 맙시다. 확인하러 오는 헬기가 있다면, 그 헬기에 운명을 걸어 보는 겁니다."), TEXT("Keeper"), TEXT("Let's both ignore the officer's call on the morning of day eight. If they send a helicopter to check on us, we'll take our chances with it.")},
        {TEXT("7호 등대"), bSevenAgreed
            ? TEXT("매일 연락해 준 사람이니까 믿을게요. 저도 받지 않겠어요. 그날 아침에 다시 연락해요.")
            : TEXT("미안해요, 8호. 아직 그 정도로 당신을 믿을 수는 없어요. 저는 작전관 전화를 받을래요."), TEXT("Lighthouse No. 7"), bSevenAgreed
            ? TEXT("You called me every day. I trust you. I won't answer either. Call me again that morning.")
            : TEXT("I'm sorry, No. 8. I don't know you well enough to trust you with this. I'll answer the officer's call.")},
        {TEXT("통신기"), TEXT("교신을 마쳤다."), TEXT("Communicator"), TEXT("The call ends.")}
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
    OpenProgram({Day, {{TEXT("문 앞"), TEXT("헬기 소리가 가까워진 뒤, 발소리가 복도를 지나 문 앞에서 멈춘다. 잠시 후 문을 두드리는 소리가 들린다."), TEXT("At the Door"), TEXT("A helicopter draws closer. Footsteps come down the hall and stop outside your door. A moment later, someone knocks."), false, true}}}, false);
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
            {TEXT("문 앞"), TEXT("문을 열어 주자, 방문자가 점검하러 왔다고 말한다. 잠시 뒤 통신기에서 길고 익숙한 신호음이 울린다."), TEXT("At the Door"), TEXT("You open the door. The visitor says they're here to inspect the lighthouse. A moment later, a long, familiar tone sounds from the communicator.")},
            {TEXT("통신기"), TEXT("7호의 교신도 조용해진다. 두 사람 모두 지난 일주일을 잊는다."), TEXT("Communicator"), TEXT("No. 7's line goes quiet too. Neither of you remembers the last week.")}
        }}, false);
        FollowUp = EFollowUp::MemoryBriefing;
        return true;
    }

    FDGStoryProgram Escape{Day, {
        {TEXT("문 앞"), TEXT("문이 열리는 순간 방문자를 기습한다. 그의 제복으로 갈아입은 뒤, 보급 헬기를 탈취한다."), TEXT("At the Door"), TEXT("You catch the visitor off guard as the door opens. You change into their uniform and take the supply helicopter.")}
    }};
    if (bSevenLost)
    {
        Escape.Lines.Add({TEXT("바다"), TEXT("8호는 헬기를 띄워 곧장 육지로 향했다. 불이 꺼진 7호는 점점 멀어졌다."), TEXT("At Sea"), TEXT("No. 8 takes off and heads straight for land. The dark tower of No. 7 recedes into the distance.")});
        Escape.Lines.Add({TEXT("플레이어"), TEXT("어쩔 수 없었어. 그날 밤엔 나도 내 등대를 지켜야 했으니까."), TEXT("Keeper"), TEXT("I had no choice. I had my own lighthouse to defend that night.")});
        Escape.Lines.Add({TEXT("육지"), TEXT("상륙한 뒤에도 8호는 같은 말을 되뇌었다. 그날 밤을 떠올릴 때마다 조금씩 더 오래. 탈출 엔딩."), TEXT("On Land"), TEXT("After landing, No. 8 kept repeating those words, lingering on them a little longer each time that night came to mind. Escape Ending.")});
    }
    else if (bSevenAgreed)
    {
        Escape.Lines.Add({TEXT("7호 등대"), TEXT("설마 당신이 8호예요? 생각보다 더 잘생겼네요. 이렇게 얼굴 보고 인사하니까 이상하다. 반가워요, 8호."), TEXT("Lighthouse No. 7"), TEXT("Wait, you're No. 8? You're even more handsome than I imagined. It's strange saying hello face to face. Nice to meet you, No. 8.")});
        Escape.Lines.Add({TEXT("육지"), TEXT("두 사람은 바다를 건너 상륙했다. 혹시 모를 추적을 피해 외딴 산골 마을로 들어갔다."), TEXT("On Land"), TEXT("They cross the sea and land. In case anyone comes looking, they head for a remote mountain village.")});
        Escape.Lines.Add({TEXT("산골 마을"), TEXT("그곳에서 두 사람은 함께 살아갔다. 탈출 엔딩."), TEXT("Mountain Village"), TEXT("The two make a life together there. Escape Ending.")});
    }
    else
    {
        Escape.Lines.Add({TEXT("7호 등대"), TEXT("누구신가요? 저는 이 등대를 지켜야 하는데요. 작전관님께 다시 연락해서 물어볼게요. 먼저 가세요."), TEXT("Lighthouse No. 7"), TEXT("Who are you? I'm supposed to guard this lighthouse. I'll call the Operations Officer and ask. You go ahead.")});
        Escape.Lines.Add({TEXT("바다"), TEXT("7호는 등대에 남고, 8호는 혼자 바다를 건넜다."), TEXT("At Sea"), TEXT("No. 7 stays at the lighthouse. No. 8 crosses the sea alone.")});
        Escape.Lines.Add({TEXT("육지"), TEXT("뒤쫓아 올까 걱정했지만 아무도 오지 않았다. 비어 버린 등대부터 다시 채워야 했으니, 추적에 보낼 사람까지는 없었던 걸지도 모른다. 탈출 엔딩."), TEXT("On Land"), TEXT("No. 8 worried about being followed, but no one came. They had an empty lighthouse to staff and maybe no one left to spare for a search. Escape Ending.")});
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
    Again.Lines.Add({TEXT("1일차"), TEXT("등대 근무 첫날이 다시 시작된다. 순환 엔딩."), TEXT("Day 1"), TEXT("Your first day on lighthouse duty begins again. Loop Ending.")});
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
