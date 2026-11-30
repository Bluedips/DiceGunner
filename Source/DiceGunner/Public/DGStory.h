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
    UPROPERTY(Config, EditAnywhere, Category="Story", meta=(ClampMin="0")) int32 DailyEnergy = 12;
};

UCLASS()
class DICEGUNNER_API UDGStory : public UActorComponent
{
    GENERATED_BODY()
public:
    void BeginDay(int32 DayNumber);
    void EndDay();
    void AnswerCall();
    void TuneRadio(const TCHAR* Forecast);
    void Advance();
    bool IsRinging() const { return bRinging; }
    bool IsOpen() const { return ActiveLines.IsValidIndex(LineIndex); }
    bool IsRadioOpen() const { return bRadio && IsOpen(); }
    bool IsFirstBriefingRequired() const { return Day == 1 && !bBriefingComplete; }
    int32 GetLineIndex() const { return LineIndex; }
    int32 GetLineCount() const { return ActiveLines.Num(); }
    const FDGStoryLine& GetLine() const { return ActiveLines[LineIndex]; }

private:
    void PlayRing();
    void OpenProgram(const FDGStoryProgram& Program, bool bFromRadio);
    int32 Day = 1;
    int32 LineIndex = INDEX_NONE;
    bool bRinging = false;
    bool bRadio = false;
    bool bBriefingComplete = false;
    TArray<FDGStoryLine> ActiveLines;
    FTimerHandle RingTimer;
};
