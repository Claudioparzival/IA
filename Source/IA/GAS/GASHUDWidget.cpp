// Fill out your copyright notice in the Description page of Project Settings.

#include "GASHUDWidget.h"
#include "BasicAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Blueprint/WidgetTree.h"
#include "Components/CanvasPanel.h"
#include "Components/CanvasPanelSlot.h"
#include "Components/VerticalBox.h"
#include "Components/VerticalBoxSlot.h"
#include "Components/SizeBox.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "NativeGameplayTags.h"

UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_HUD_State_Movement_Sprinting, "State.Movement.Sprinting");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_HUD_State_Debuff_Stunned, "State.Debuff.Stunned");
UE_DEFINE_GAMEPLAY_TAG_STATIC(TAG_HUD_State_Dead, "State.Dead");

UTextBlock* UGASHUDWidget::MakeText(const FString& Text, int32 FontSize, const FLinearColor& Color)
{
	UTextBlock* Block = WidgetTree->ConstructWidget<UTextBlock>(UTextBlock::StaticClass());
	Block->SetText(FText::FromString(Text));
	FSlateFontInfo Font = Block->GetFont();
	Font.Size = FontSize;
	Font.OutlineSettings.OutlineSize = 1;
	Block->SetFont(Font);
	Block->SetColorAndOpacity(FSlateColor(Color));
	return Block;
}

void UGASHUDWidget::NativeOnInitialized()
{
	Super::NativeOnInitialized();

	UCanvasPanel* Root = WidgetTree->ConstructWidget<UCanvasPanel>(UCanvasPanel::StaticClass(), TEXT("Root"));
	WidgetTree->RootWidget = Root;

	// --- Panel de vida: arriba a la izquierda, ancho = 28% de la pantalla (se estira con la resolucion)
	UVerticalBox* StatsBox = WidgetTree->ConstructWidget<UVerticalBox>(UVerticalBox::StaticClass());
	if (UCanvasPanelSlot* CanvasSlot = Root->AddChildToCanvas(StatsBox))
	{
		CanvasSlot->SetAnchors(FAnchors(0.02f, 0.03f, 0.30f, 0.03f));
		CanvasSlot->SetOffsets(FMargin(0.f));
		CanvasSlot->SetAutoSize(true);
	}

	HealthText = MakeText(TEXT("SALUD 100 / 100"), 18, FLinearColor::White);
	StatsBox->AddChildToVerticalBox(HealthText);

	USizeBox* BarSize = WidgetTree->ConstructWidget<USizeBox>(USizeBox::StaticClass());
	BarSize->SetHeightOverride(22.f);
	HealthBar = WidgetTree->ConstructWidget<UProgressBar>(UProgressBar::StaticClass());
	HealthBar->SetPercent(1.f);
	HealthBar->SetFillColorAndOpacity(FLinearColor(0.1f, 0.85f, 0.2f));
	BarSize->AddChild(HealthBar);
	if (UVerticalBoxSlot* BarSlot = StatsBox->AddChildToVerticalBox(BarSize))
	{
		BarSlot->SetHorizontalAlignment(HAlign_Fill);
		BarSlot->SetPadding(FMargin(0.f, 4.f));
	}

	StateText = MakeText(TEXT("Armor 50"), 14, FLinearColor(0.8f, 0.8f, 0.8f));
	StatsBox->AddChildToVerticalBox(StateText);

	// --- Aviso de muerte: centrado
	DeathText = MakeText(TEXT(""), 40, FLinearColor(1.f, 0.2f, 0.2f));
	DeathText->SetJustification(ETextJustify::Center);
	DeathText->SetVisibility(ESlateVisibility::Collapsed);
	if (UCanvasPanelSlot* DeathSlot = Root->AddChildToCanvas(DeathText))
	{
		DeathSlot->SetAnchors(FAnchors(0.5f, 0.4f));
		DeathSlot->SetAlignment(FVector2D(0.5f, 0.5f));
		DeathSlot->SetAutoSize(true);
	}

	// --- Controles: abajo a la derecha
	UTextBlock* Controls = MakeText(TEXT("Shift: correr   F: disparar   G: escudo del dummy"), 14, FLinearColor(1.f, 1.f, 1.f, 0.8f));
	if (UCanvasPanelSlot* ControlsSlot = Root->AddChildToCanvas(Controls))
	{
		ControlsSlot->SetAnchors(FAnchors(0.98f, 0.97f));
		ControlsSlot->SetAlignment(FVector2D(1.f, 1.f));
		ControlsSlot->SetAutoSize(true);
	}
}

void UGASHUDWidget::BindToASC(UAbilitySystemComponent* InASC)
{
	ASC = InASC;
	if (!InASC)
	{
		return;
	}

	InASC->GetGameplayAttributeValueChangeDelegate(UBasicAttributeSet::GetHealthAttribute()).AddUObject(this, &UGASHUDWidget::OnAttributeChanged);
	InASC->GetGameplayAttributeValueChangeDelegate(UBasicAttributeSet::GetMaxHealthAttribute()).AddUObject(this, &UGASHUDWidget::OnAttributeChanged);
	InASC->GetGameplayAttributeValueChangeDelegate(UBasicAttributeSet::GetArmorAttribute()).AddUObject(this, &UGASHUDWidget::OnAttributeChanged);

	InASC->RegisterGameplayTagEvent(TAG_HUD_State_Movement_Sprinting, EGameplayTagEventType::NewOrRemoved).AddUObject(this, &UGASHUDWidget::OnStateTagChanged);
	InASC->RegisterGameplayTagEvent(TAG_HUD_State_Debuff_Stunned, EGameplayTagEventType::NewOrRemoved).AddUObject(this, &UGASHUDWidget::OnStateTagChanged);

	Refresh();
}

void UGASHUDWidget::NativeDestruct()
{
	if (UAbilitySystemComponent* OldASC = ASC.Get())
	{
		OldASC->GetGameplayAttributeValueChangeDelegate(UBasicAttributeSet::GetHealthAttribute()).RemoveAll(this);
		OldASC->GetGameplayAttributeValueChangeDelegate(UBasicAttributeSet::GetMaxHealthAttribute()).RemoveAll(this);
		OldASC->GetGameplayAttributeValueChangeDelegate(UBasicAttributeSet::GetArmorAttribute()).RemoveAll(this);
		OldASC->RegisterGameplayTagEvent(TAG_HUD_State_Movement_Sprinting, EGameplayTagEventType::NewOrRemoved).RemoveAll(this);
		OldASC->RegisterGameplayTagEvent(TAG_HUD_State_Debuff_Stunned, EGameplayTagEventType::NewOrRemoved).RemoveAll(this);
	}
	Super::NativeDestruct();
}

void UGASHUDWidget::OnAttributeChanged(const FOnAttributeChangeData& Data)
{
	Refresh();
}

void UGASHUDWidget::OnStateTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	Refresh();
}

void UGASHUDWidget::Refresh()
{
	UAbilitySystemComponent* CurrentASC = ASC.Get();
	if (!CurrentASC || !HealthBar)
	{
		return;
	}

	const float Health = CurrentASC->GetNumericAttribute(UBasicAttributeSet::GetHealthAttribute());
	const float MaxHealth = FMath::Max(CurrentASC->GetNumericAttribute(UBasicAttributeSet::GetMaxHealthAttribute()), 1.f);
	const float Armor = CurrentASC->GetNumericAttribute(UBasicAttributeSet::GetArmorAttribute());
	const float Pct = FMath::Clamp(Health / MaxHealth, 0.f, 1.f);

	HealthBar->SetPercent(Pct);
	// Verde -> amarillo -> rojo segun la vida
	HealthBar->SetFillColorAndOpacity(Pct > 0.5f ? FLinearColor(0.1f, 0.85f, 0.2f) : (Pct > 0.25f ? FLinearColor(0.95f, 0.75f, 0.1f) : FLinearColor(0.9f, 0.1f, 0.1f)));
	HealthText->SetText(FText::FromString(FString::Printf(TEXT("SALUD %.1f / %.0f"), Health, MaxHealth)));

	FString State = FString::Printf(TEXT("Armor %.0f"), Armor);
	if (CurrentASC->HasMatchingGameplayTag(TAG_HUD_State_Movement_Sprinting))
	{
		State += TEXT("   |   CORRIENDO");
	}
	if (CurrentASC->HasMatchingGameplayTag(TAG_HUD_State_Debuff_Stunned))
	{
		State += TEXT("   |   ATURDIDO");
	}
	StateText->SetText(FText::FromString(State));
}

void UGASHUDWidget::ShowDeath(float RespawnDelay)
{
	if (UWorld* World = GetWorld())
	{
		RespawnAtTime = World->GetTimeSeconds() + RespawnDelay;
	}
	DeathText->SetVisibility(ESlateVisibility::HitTestInvisible);
}

void UGASHUDWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);

	if (RespawnAtTime > 0.0 && GetWorld())
	{
		const double Remaining = FMath::Max(RespawnAtTime - GetWorld()->GetTimeSeconds(), 0.0);
		DeathText->SetText(FText::FromString(FString::Printf(TEXT("HAS MUERTO\nReapareciendo en %d..."), FMath::CeilToInt(Remaining))));
	}
}
