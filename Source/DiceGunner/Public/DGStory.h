#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/DeveloperSettings.h"
#include "DGStory.generated.h"

USTRUCT()
struct FDGStoryLine
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere) FString Speaker;
    UPROPERTY(EditAnywhere, meta=(MultiLine=true)) FString Text;
    UPROPERTY(EditAnywhere) FString EnglishSpeaker;
    UPROPERTY(EditAnywhere, meta=(MultiLine=true)) FString EnglishText;
    UPROPERTY(EditAnywhere) bool bSevenHelpChoice = false;
    UPROPERTY(EditAnywhere) bool bDoorChoice = false;
    UPROPERTY(EditAnywhere) bool bRevealsSevenNumber = false;
};

USTRUCT()
struct FDGStoryProgram
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, meta=(ClampMin="1")) int32 Day = 1;
    UPROPERTY(EditAnywhere) TArray<FDGStoryLine> Lines;
};

UCLASS(Config=Game, DefaultConfig, meta=(DisplayName="Dice Gunner Story"))
class DICEGUNNER_API UDGStorySettings : public UDeveloperSettings
{
    GENERATED_BODY()
public:
    UDGStorySettings();
    virtual FName GetCategoryName() const override { return TEXT("Game"); }

    UPROPERTY(Config, EditAnywhere, Category="Story") TArray<FDGStoryProgram> Calls;
    UPROPERTY(Config, EditAnywhere, Category="Story") TArray<FDGStoryProgram> RadioPrograms;
    UPROPERTY(Config, EditAnywhere, Category="Story") TArray<FDGStoryProgram> NeighborCalls;
    UPROPERTY(Config, EditAnywhere, Category="Story") FDGStoryProgram NeighborIntro;
    UPROPERTY(Config, EditAnywhere, Category="Story") TArray<FDGStoryProgram> SevenDailyCalls;
    UPROPERTY(Config, EditAnywhere, Category="Story", meta=(ClampMin="0.1")) float NeighborIntroDelay = 3.f;
    UPROPERTY(Config, EditAnywhere, Category="Story", meta=(ClampMin="1")) float FinalCallTimeout = 12.f;
};

UCLASS()
class DICEGUNNER_API UDGStory : public UActorComponent
{
    GENERATED_BODY()
public:
    void BeginDay(int32 DayNumber);
    void EndDay();
    void AnswerCall();
    void OpenDial();
    void CloseDial();
    void EnterDialDigit(int32 Digit);
    void EraseDialDigit();
    void SubmitDial();
    bool IsDialOpen() const { return bDialOpen; }
    const FString& GetDialNumber() const { return DialNumber; }
    const TCHAR* GetDialMessage(bool bKorean) const;
    static const TCHAR* GetSevenNumber();
    bool KnowsSevenNumber() const { return bKnowsSevenNumber; }
    void TuneRadio(const TCHAR* Forecast, const TCHAR* EnglishForecast);
    void Advance();
    bool IsSevenHelpChoiceOpen() const { return IsOpen() && GetLine().bSevenHelpChoice; }
    bool ChooseSevenHelp(int32 Slot);
    bool IsDoorChoiceOpen() const { return IsOpen() && GetLine().bDoorChoice; }
    bool ChooseDoor(int32 Slot);
    bool IsEndingDay() const { return Day == 8; }
    bool IsEndingFinished() const { return bEndingFinished; }
    bool IsMemoryReset() const { return bMemoryReset; }
    bool HasPromisedSevenHelp() const { return bPromisedSevenHelp; }
    bool IsSevenLost() const { return bSevenLost; }
    void MarkSevenLost() { bSevenLost = true; }
    bool IsRinging() const { return bRinging; }
    bool IsOpen() const { return ActiveLines.IsValidIndex(LineIndex); }
    bool IsRadioOpen() const { return bRadio && IsOpen(); }
    bool IsFirstBriefingRequired() const { return Day == 1 && !bBriefingComplete; }
    bool IsFirstNeighborCallRequired() const;
    bool CanContactNeighbor() const;
    int32 GetLineIndex() const { return LineIndex; }
    int32 GetDisplayRevision() const { return DisplayRevision; }
    int32 GetLineCount() const { return ActiveLines.Num(); }
    const FDGStoryLine& GetLine() const { return ActiveLines[LineIndex]; }

private:
    void PlayRing();
    void BeginRinging();
    void MissFinalCall();
    void StartArrival();
    void ShowDoorChoice();
    void BeginMemoryEnding();
    void OpenEscapeConversation();
    void ContactNeighbor(bool bCallSeven);
    void OpenProgram(const FDGStoryProgram& Program, bool bFromRadio);
    int32 Day = 1;
    int32 LineIndex = INDEX_NONE;
    int32 DisplayRevision = 0;
    bool bRinging = false;
    bool bRadio = false;
    bool bDialOpen = false;
    bool bKnowsSevenNumber = false;
    FString DialNumber;
    enum class EDialError : uint8 { None, Incomplete, OwnNumber, UnknownNumber };
    EDialError DialError = EDialError::None;
    bool bBriefingComplete = false;
    bool bNeighborIntroAnswered = false;
    bool bSevenHelpDecided = false;
    bool bPromisedSevenHelp = false;
    bool bSevenLost = false;
    enum class EFollowUp : uint8 { None, DaySixOfficer, Arrival, MemoryBriefing, FinishEnding };
    EFollowUp FollowUp = EFollowUp::None;
    bool bHeardDayFiveRadio = false;
    bool bDaySixThanksPending = false;
    bool bDaySixThanksReceived = false;
    bool bDaySixOfficerAnswered = false;
    bool bEscapeDiscussed = false;
    bool bSevenAgreed = false;
    bool bFinalCallMissed = false;
    bool bWaitingForArrival = false;
    bool bEndingFinished = false;
    bool bMemoryReset = false;
    TSet<int32> SevenContactDays;
    bool bContactedNineToday = false;
    TArray<FDGStoryLine> ActiveLines;
    FTimerHandle RingTimer;
    FTimerHandle NeighborCallTimer;
    FTimerHandle FinalCallTimer;
    FTimerHandle ArrivalTimer;
};
