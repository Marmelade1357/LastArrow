#include "UI/LAHUD.h"
#include "LastArrow.h"
#include "Engine/StaticMeshActor.h"
#include "World/LAShopBuilding.h"
#include "Engine/GameViewportClient.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"
#include "Styling/CoreStyle.h"
#include "UI/LAUiInput.h"
#include "Kismet/GameplayStatics.h"
#include "Arrows/LAArrowDefinition.h"
#include "Arrows/LALoadoutComponent.h"
#include "Arrows/LAUpgradeDefinition.h"
#include "Core/LAGameState.h"
#include "World/LALayout.h"
#include "UI/LARunScreenWidget.h"
#include "UI/LAMenuWidget.h"
#include "UI/LAPauseWidget.h"
#include "UI/LATowerWidget.h"
#include "UI/LATowerCommandWidget.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "TimerManager.h"
#include "Towers/LATower.h"
#include "Towers/LATowerSite.h"
#include "Settings/LASettings.h"
#include "UI/LAShopWidget.h"
#include "UI/LARouteWidget.h"
#include "Misc/CommandLine.h"
#include "World/LAShopBuilding.h"
#include "Debug/LAShowcase.h"
#include "Debug/LAEnvTour.h"
#include "Blueprint/UserWidget.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "UI/LAHitFeedbackMath.h"
#include "UI/LAGoldBarMath.h"
#include "Castle/LADefenseStructure.h"
#include "Castle/LAGateFxMath.h"
#include "Combat/LAHealthComponent.h"
#include "EngineUtils.h"
#include "Castle/LATreasureVault.h"
#include "Core/LAGameState.h"
#include "Player/LAPlayerCharacter.h"
#include "Weapons/LABowComponent.h"
#include "Weapons/LABowFeelMath.h"
#include "Weapons/LABowTypes.h"
#include "Weapons/LABallisticsMath.h"
#include "Enemies/LADuckBase.h"
#include "Enemies/LAEnemyRegistry.h"
#include "Enemies/LAAffix.h"
#include "Enemies/LAEnemyLane.h"
#include "Data/LADuckTypeData.h"
#include "GameFramework/PlayerController.h"

void ALAHUD::BeginPlay()
{
	Super::BeginPlay();
	// Nur im fertigen Spiel (im Editor ist alles schon übersetzt); -LALoadingTest zeigt es zum Ausprobieren auch dort
	if (!GIsEditor || FParse::Param(FCommandLine::Get(), TEXT("LALoadingTest")))
	{
		ShowLoadingOverlay();
	}
}

void ALAHUD::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateLoadingOverlay();   // im Tick, nicht im Zeichnen: ohne Welt wird der HUD vielleicht gar nicht gezeichnet
}

void ALAHUD::ShowLoadingOverlay()
{
	UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	if (!Viewport || LoadingOverlay.IsValid())
	{
		return;
	}
	auto Line = [](const TCHAR* Text, int32 Size, FLinearColor Color, bool bBold)
	{
		return SNew(STextBlock).Text(FText::FromString(Text)).Font(FCoreStyle::GetDefaultFontStyle(bBold ? "Bold" : "Regular", Size)).ColorAndOpacity(Color).Justification(ETextJustify::Center);
	};
	LoadingOverlay = SNew(SBorder)
		.BorderImage(FCoreStyle::Get().GetBrush("GenericWhiteBox"))
		.BorderBackgroundColor(FLinearColor(0.02f, 0.02f, 0.04f, 1.f))
		.HAlign(HAlign_Center)
		.VAlign(VAlign_Center)
		[
			SNew(SVerticalBox)
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 18.f)[ Line(TEXT("LAST ARROW"), 56, FLinearColor(1.f, 0.85f, 0.25f), true) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 0.f, 0.f, 8.f)[ Line(TEXT("Grafik-Shader werden vorbereitet ..."), 26, FLinearColor::White, true) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)[ Line(TEXT("Das ist nur beim ersten Start so und kann ein bis zwei Minuten dauern. Das Bild kann dabei stehen bleiben."), 16, FLinearColor(0.8f, 0.82f, 0.9f), false) ]
			+ SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0.f, 6.f, 0.f, 0.f)[ Line(TEXT("Danach startet das Spiel schnell."), 16, FLinearColor(0.8f, 0.82f, 0.9f), false) ]
		];
	Viewport->AddViewportWidgetContent(LoadingOverlay.ToSharedRef(), 1000);
	Viewport->bDisableWorldRendering = true;   // die ersten Bilder ohne Welt: so kommt der Hinweis sofort auf den Schirm, bevor die Shader-Wartezeit beginnt
	LoadingStart = FPlatformTime::Seconds();
	LastFrameTime = LoadingStart;
	LoadingFrames = 0;
	SmoothFrames = 0;
}

void ALAHUD::UpdateLoadingOverlay()
{
	if (!LoadingOverlay.IsValid())
	{
		return;
	}
	UGameViewportClient* Viewport = GetWorld() ? GetWorld()->GetGameViewport() : nullptr;
	const double Now = FPlatformTime::Seconds();
	const double Frame = Now - LastFrameTime;
	LastFrameTime = Now;
	++LoadingFrames;
	if (LoadingFrames == 6 && Viewport)
	{
		Viewport->bDisableWorldRendering = false;   // der Hinweis war schon zu sehen: jetzt wird die Welt gezeichnet (und die Shader gebaut)
	}
	if (LoadingFrames > 6)
	{
		SmoothFrames = Frame < 0.1 ? SmoothFrames + 1 : 0;
		// Weg, sobald die Bilder wieder flüssig laufen (30 ruhige Bilder in Folge), aber mindestens 2 s
		if (SmoothFrames >= 30 && Now - LoadingStart > 2.0)
		{
			if (Viewport)
			{
				Viewport->RemoveViewportWidgetContent(LoadingOverlay.ToSharedRef());
			}
			LoadingOverlay.Reset();
		}
	}
}

void ALAHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!PauseScreen && GetWorld() && GetWorld()->GetNetMode() == NM_Standalone && UGameplayStatics::IsGamePaused(GetWorld()))
	{
		UGameplayStatics::SetGamePaused(GetWorld(), false);   // ohne Pausenmenü darf das Spiel nie stehen bleiben
	}

	// Hauptmenü und Character Builder: nur das Menü, kein Spiel-HUD
	const ALAGameState* MenuState = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
	const bool bMenu = MenuState && MenuState->IsMenuOpen();
	if (bMenu && !MenuScreen && PlayerOwner)
	{
		MenuScreen = CreateWidget<ULAMenuWidget>(PlayerOwner, ULAMenuWidget::StaticClass());
		if (MenuScreen)
		{
			MenuScreen->AddToViewport(30);
		}
	}
	else if (!bMenu && MenuScreen)
	{
		MenuScreen->RemoveFromParent();
		MenuScreen = nullptr;
	}
	if (bMenu)
	{
		ClosePause();
		return;
	}
#if !UE_BUILD_SHIPPING
	// Entwicklung: -LAPause[=<Reiter>] öffnet das Pausenmenü (mit Zahl gleich die Einstellungen) kurz nach dem Start
	static bool bPauseShown = false;
	if (!bPauseShown && GetWorld()->GetTimeSeconds() > 3.f && FString(FCommandLine::Get()).Contains(TEXT("-LAPause")))
	{
		bPauseShown = true;
		int32 Tab = -1;
		FParse::Value(FCommandLine::Get(), TEXT("LAPause="), Tab);
		OpenPause(Tab);
	}
#endif
	// Routenwahl vor einer normalen Welle: Vollbild-Auswahl, solange sie offen ist
	const bool bRoute = MenuState && MenuState->IsRoutePending() && MenuState->GetRunPhase() == ELARunPhase::Prep && !ALAEnvTour::IsActive();
	if (bRoute && !RouteScreen && PlayerOwner)
	{
		CloseShop();
		RouteScreen = CreateWidget<ULARouteWidget>(PlayerOwner, ULARouteWidget::StaticClass());
		if (RouteScreen)
		{
			RouteScreen->AddToViewport(28);
		}
	}
	else if (!bRoute && RouteScreen)
	{
		RouteScreen->RemoveFromParent();
		RouteScreen = nullptr;
	}
	if (ALAEnvTour::IsActive())
	{
		return;   // Umgebungs-Rundflug: nur die Welt im Bild
	}
	if (ALAShowcase::IsActive())
	{
		// Schaufenster: nur die Beschriftung, kein Spiel-HUD
		if (Canvas)
		{
			float W = 0.f;
			float H = 0.f;
			GetTextSize(ALAShowcase::GetLabel(), W, H, GEngine->GetLargeFont(), 1.f);
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), (Canvas->SizeX - W) * 0.5f - 14.f, 14.f, W + 28.f, H + 16.f);
			DrawText(ALAShowcase::GetLabel(), FLinearColor::White, (Canvas->SizeX - W) * 0.5f, 22.f, GEngine->GetLargeFont(), 1.f);
		}
		return;
	}
	if (!RunScreen && PlayerOwner)
	{
		RunScreen = CreateWidget<ULARunScreenWidget>(PlayerOwner, ULARunScreenWidget::StaticClass());
		if (RunScreen)
		{
			RunScreen->AddToViewport(20);
		}
	}

	if (Canvas)
	{
		DrawGoldBar();   // auch ohne Spielfigur sichtbar
		DrawGateBars();
		DrawGateOverview();
		if (CommandScreen)
		{
			const ALAGameState* CommandState = GetWorld()->GetGameState<ALAGameState>();
			const ELARunPhase Phase = CommandState ? CommandState->GetRunPhase() : ELARunPhase::Prep;
			if (!CommandState || CommandState->IsMenuOpen() || CommandState->IsRoutePending() || (Phase != ELARunPhase::Prep && Phase != ELARunPhase::Wave))
			{
				CloseTower();   // die Belohnungswahl oder das Ende übernimmt Maus und Bild
			}
		}
		if (!CommandScreen)
		{
			DrawRunStatus();
			DrawAffixLabels();   // im Turmkommando nicht: Banner und Fortschrittsbalken lägen quer über der Karte
		}
#if !UE_BUILD_SHIPPING
		// Entwicklung: -LAShopOpen öffnet das Händlerfenster gleich (für Bildschirmfotos)
		static bool bShopShown = false;
		const ALAGameState* DevState = GetWorld()->GetGameState<ALAGameState>();
		if (!bShopShown && DevState && DevState->GetStepCount() > 0 && GetWorld()->GetTimeSeconds() > 8.0 && FParse::Param(FCommandLine::Get(), TEXT("LAShopOpen")))
		{
			if (FParse::Param(FCommandLine::Get(), TEXT("LAWeaponShop")))
			{
				// Waffenhändler: Gold drauflegen, eine Waffe kaufen und das Fenster öffnen (für Bildschirmfotos)
				PlayerOwner->ConsoleCommand(TEXT("LAGold 400"));
				FString BuyName;
				if (FParse::Value(FCommandLine::Get(), TEXT("LAWeaponGive="), BuyName))
				{
					PlayerOwner->ConsoleCommand(FString::Printf(TEXT("GiveArrow %s"), *BuyName));
				}
				ToggleWeaponShop();
				bShopShown = ShopScreen != nullptr;
			}
			else
			{
				ToggleShop(true);
				bShopShown = IsTowerOpen();
			}   // klappt es noch nicht (z. B. Spielfigur fehlt noch), wird es im nächsten Bild erneut versucht
			if (bShopShown && FParse::Param(FCommandLine::Get(), TEXT("LAShopSelect")))
			{
				for (TActorIterator<ALATowerSite> SiteIt(GetWorld()); SiteIt; ++SiteIt)
				{
					if (SiteIt->HasTower())
					{
						SelectTowerSite(*SiteIt);
						break;
					}
				}
			}
			UE_LOG(LogTemp, Display, TEXT("LAShopOpen: Turmkommando offen = %d"), bShopShown ? 1 : 0);
		}
#endif
		if (const ALAPlayerCharacter* ShieldPlayer = Cast<ALAPlayerCharacter>(GetOwningPawn()))
		{
			const float Since = GetWorld()->GetTimeSeconds() - ShieldPlayer->GetShieldHitTime();
			if (Since >= 0.f && Since < 2.2f)
			{
				const float Fade = 1.f - FMath::Clamp((Since - 1.4f) / 0.8f, 0.f, 1.f);
				float SW = 0.f;
				float SH = 0.f;
				const FString Note = TEXT("Das Schild des Feindes hält dich auf");
				GetTextSize(Note, SW, SH, GEngine->GetLargeFont());
				DrawRect(FLinearColor(0.f, 0.15f, 0.05f, 0.6f * Fade), (Canvas->SizeX - SW) * 0.5f - 18.f, Canvas->SizeY * 0.3f - 8.f, SW + 36.f, SH + 16.f);
				DrawText(Note, FLinearColor(0.5f, 1.f, 0.65f, Fade), (Canvas->SizeX - SW) * 0.5f, Canvas->SizeY * 0.3f, GEngine->GetLargeFont());
			}
		}
		// Der Hinweis auf den Händler erscheint nur zu Beginn des Spiels kurz (12 s), blendet ein und aus und kommt nicht wieder
		if (!IsTowerOpen() && GetOwningPawn() && TowerPromptTime < 12.f)
		{
			TowerPromptTime += GetWorld()->GetDeltaSeconds();
			const float Fade = FMath::Clamp(FMath::Min(TowerPromptTime, 12.f - TowerPromptTime) / 1.f, 0.f, 1.f);
			float PW = 0.f;
			float PH = 0.f;
			const FString Prompt = TEXT("[R]  Turmkommando: Türme bauen und verbessern     [H]  Waffenhändler am Stand in der Burg");
			GetTextSize(Prompt, PW, PH, GEngine->GetLargeFont());
			DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f * Fade), (Canvas->SizeX - PW) * 0.5f - 16.f, Canvas->SizeY * 0.72f - 6.f, PW + 32.f, PH + 12.f);
			DrawText(Prompt, FLinearColor(1.f, 0.85f, 0.3f, Fade), (Canvas->SizeX - PW) * 0.5f, Canvas->SizeY * 0.72f, GEngine->GetLargeFont());
		}
	}

	const ALAPlayerCharacter* Player = Cast<ALAPlayerCharacter>(GetOwningPawn());
	if (!Player || !Canvas || CommandScreen)
	{
		return;
	}
	// Am Stand des Waffenhändlers: Hinweis auf die Taste
	if (!ShopScreen && !TowerScreen && !PauseScreen && ALAShopBuilding::IsInRange(Player->GetActorLocation()))
	{
		float HW = 0.f;
		float HH = 0.f;
		const FString Hint = TEXT("[H]  Waffenhändler");
		GetTextSize(Hint, HW, HH, GEngine->GetLargeFont());
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), (Canvas->SizeX - HW) * 0.5f - 16.f, Canvas->SizeY * 0.62f - 6.f, HW + 32.f, HH + 12.f);
		DrawText(Hint, FLinearColor(1.f, 0.85f, 0.3f), (Canvas->SizeX - HW) * 0.5f, Canvas->SizeY * 0.62f, GEngine->GetLargeFont());
	}

	ULABowComponent* Bow = Player->GetBow();
	if (BoundBow.Get() != Bow)
	{
		if (ULABowComponent* Old = BoundBow.Get())
		{
			Old->OnHitConfirmed.RemoveDynamic(this, &ALAHUD::HandleHitConfirmed);
		}
		Bow->OnHitConfirmed.AddDynamic(this, &ALAHUD::HandleHitConfirmed);
		BoundBow = Bow;
	}

#if !UE_BUILD_SHIPPING
	// Entwicklung: -LAWeaponSelect=N wählt die Waffe in Slot N, sobald sie da ist (für Bildschirmfotos); -LAWeaponGive=Name legt sie vorher in den Köcher
	{
		int32 WantedKind = -1;
		static bool bGiven = false;
		FString GiveName;
		if (!bGiven && FParse::Value(FCommandLine::Get(), TEXT("LAWeaponGive="), GiveName) && GetWorld()->GetTimeSeconds() > 6.0)
		{
			bGiven = true;
			PlayerOwner->ConsoleCommand(FString::Printf(TEXT("GiveArrow %s"), *GiveName));
		}
		// -LAFireFrom=<s> -LAFireTo=<s>: hält den Abzug in dieser Zeit gedrückt (Bilder vom Dauerfeuer und Nachladen)
		static float FireFrom = -1.f, FireTo = -1.f;
		static bool bFireRead = false, bFirePressed = false;
		if (!bFireRead)
		{
			bFireRead = true;
			FParse::Value(FCommandLine::Get(), TEXT("LAFireFrom="), FireFrom);
			FParse::Value(FCommandLine::Get(), TEXT("LAFireTo="), FireTo);
		}
		if (FireFrom >= 0.f)
		{
			const double Now = GetWorld()->GetTimeSeconds();
			if (!bFirePressed && Now >= FireFrom && Now < FireTo)
			{
				bFirePressed = true;
				Bow->PressFire();
			}
			else if (bFirePressed && Now >= FireTo)
			{
				bFirePressed = false;
				FireFrom = -1.f;
				Bow->ReleaseFire();
			}
		}
		// -LARedeem=<Code>: löst den Geheimcode des Waffenhändlers ein (Test ohne Tippen)
		static bool bRedeemed = false;
		FString RedeemCode;
		if (!bRedeemed && FParse::Value(FCommandLine::Get(), TEXT("LARedeem="), RedeemCode) && GetWorld()->GetTimeSeconds() > 7.0)
		{
			bRedeemed = true;
			if (ALAPlayerCharacter* P = const_cast<ALAPlayerCharacter*>(Cast<ALAPlayerCharacter>(GetOwningPawn())))
			{
				P->Server_RedeemCode(RedeemCode);
			}
		}
		// -LAWallDemo: stellt Tripo-Mauerstücke und Torpfeiler vor die Burg (Bilder zum Abgleich mit der alten Mauer)
		static bool bWallDemo = false;
		if (!bWallDemo && FParse::Param(FCommandLine::Get(), TEXT("LAWallDemo")) && GetWorld()->GetTimeSeconds() > 6.5)
		{
			bWallDemo = true;
			UStaticMesh* Wall = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Tripo/Wall/Wall.Wall"), nullptr, LOAD_Quiet | LOAD_NoWarn);
			UStaticMesh* Pillar = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/LastArrow/Art/Tripo/Pillar/Pillar.Pillar"), nullptr, LOAD_Quiet | LOAD_NoWarn);
			auto Place = [this](UStaticMesh* Mesh, const FVector& At, float Yaw)
			{
				if (!Mesh) { return; }
				AStaticMeshActor* Actor = GetWorld()->SpawnActor<AStaticMeshActor>(At, FRotator(0.f, Yaw, 0.f));
				Actor->GetStaticMeshComponent()->SetMobility(EComponentMobility::Movable);
				Actor->GetStaticMeshComponent()->SetStaticMesh(Mesh);
				Actor->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			};
			// vor der Burg, quer zum Blick: Pfeiler, Mauer, Mauer, Pfeiler
			Place(Pillar, FVector(-7300.0, -100.0, 0.0), 0.f);
			Place(Wall, FVector(-7300.0, 100.0 + 200.0, 0.0), 90.f);
			Place(Wall, FVector(-7300.0, 100.0 + 600.0, 0.0), 90.f);
			Place(Pillar, FVector(-7300.0, 100.0 + 900.0, 0.0), 0.f);
		}
		// -LAProbeVault: tastet rund um die Schatztruhe nach Hindernissen für die Spielfigur und schreibt sie ins Log (Entwicklung)
		static bool bProbed = false;
		if (!bProbed && FParse::Param(FCommandLine::Get(), TEXT("LAProbeVault")) && GetWorld()->GetTimeSeconds() > 6.5)
		{
			bProbed = true;
			if (const ALAGameState* ProbeState = GetWorld()->GetGameState<ALAGameState>())
			{
				if (const ALATreasureVault* Vault = ProbeState->GetVault())
				{
					const FVector Center = Vault->GetActorLocation();
					UE_LOG(LogTemp, Display, TEXT("Truhe: Standort %s"), *Center.ToString());
					for (int32 Dir = 0; Dir < 8; ++Dir)
					{
						const FVector Direction = FVector(FMath::Cos(Dir * UE_PI / 4.0), FMath::Sin(Dir * UE_PI / 4.0), 0.0);
						FHitResult Hit;
						FCollisionQueryParams Query(SCENE_QUERY_STAT(ProbeVault), false);
						const FVector From = Center + Direction * 600.0 + FVector(0.0, 0.0, 100.0);
						const FVector To = Center + FVector(0.0, 0.0, 100.0);
						const bool bHit = GetWorld()->SweepSingleByChannel(Hit, From, To, FQuat::Identity, ECC_LA_Player, FCollisionShape::MakeCapsule(34.f, 90.f), Query);
						UE_LOG(LogTemp, Display, TEXT("Truhe Tastung %d: %s Abstand %.0f cm von der Mitte, Objekt %s / %s"), Dir, bHit ? TEXT("blockiert") : TEXT("frei"),
							bHit ? FVector::Dist2D(Hit.Location, Center) : 0.0, bHit ? *GetNameSafe(Hit.GetActor()) : TEXT("-"), bHit ? *GetNameSafe(Hit.GetComponent()) : TEXT("-"));
					}
				}
			}
		}
		// -LAKnockTest: stößt den ersten Kobold zurück und schreibt Strecke und Zeit ins Log (Test des Musketen-Rückstoßes)
		static double KnockStart = -1.0;
		static TWeakObjectPtr<ALADuckBase> KnockDuck;
		static FVector KnockFrom = FVector::ZeroVector;
		if (FParse::Param(FCommandLine::Get(), TEXT("LAKnockTest")) && GetWorld()->GetTimeSeconds() > 12.0)
		{
			if (KnockStart < 0.0)
			{
				for (TActorIterator<ALADuckBase> DuckIt(GetWorld()); DuckIt; ++DuckIt)
				{
					if (!DuckIt->IsCarried())
					{
						KnockDuck = *DuckIt;
						KnockFrom = DuckIt->GetActorLocation();
						DuckIt->KnockBack(FVector(1.0, 0.0, 0.0), 1500.f);
						KnockStart = GetWorld()->GetTimeSeconds();
						UE_LOG(LogTemp, Display, TEXT("KnockTest: Start %s"), *KnockFrom.ToCompactString());
						break;
					}
				}
			}
			else if (KnockDuck.IsValid() && GetWorld()->GetTimeSeconds() - KnockStart < 1.2)
			{
				static float MaxShift = 0.f;
				MaxShift = FMath::Max(MaxShift, float(KnockDuck->GetActorLocation().X - KnockFrom.X));
				static bool bLogged = false;
				if (!bLogged && GetWorld()->GetTimeSeconds() - KnockStart > 1.1)
				{
					bLogged = true;
					UE_LOG(LogTemp, Display, TEXT("KnockTest: größte Strecke nach hinten %.0f cm"), MaxShift);
				}
			}
		}
		// -LAAffixDemo: stellt sechs Kobolde mit je einer Eigenschaft (zuletzt keine) vor die Kamera (Bilder der Eigenschaften)
		static bool bAffixDemo = false;
		if (!bAffixDemo && FParse::Param(FCommandLine::Get(), TEXT("LAAffixDemo")) && GetWorld()->GetTimeSeconds() > 8.0)
		{
			bAffixDemo = true;
			const ULADuckTypeData* DemoType = LoadObject<ULADuckTypeData>(nullptr, TEXT("/Game/LastArrow/Data/Ducks/DA_Duck_Standard.DA_Duck_Standard"));
			for (TActorIterator<ALAEnemyLane> LaneIt(GetWorld()); LaneIt && DemoType; ++LaneIt)
			{
				for (int32 i = 0; i < 6; ++i)
				{
					if (ALADuckBase* Demo = ALADuckBase::SpawnDuck(GetWorld(), DemoType, *LaneIt, 1.f))
					{
						Demo->SetActorLocation(FVector(-7600.0 - 60.0 * (i % 2), -250.0 + 100.0 * i, 120.0));
						Demo->ApplyAffixes(i < 5 ? uint8(1 << i) : uint8(0));
					}
				}
				break;
			}
		}
		// -LAEnemyDemo[=Art1,Art2,...]: stellt Kobolde (Standard: Tunnelgräber und Beschwörer) vors Tor (Prüfung der Verhalten, Bilder)
		static bool bEnemyDemo = false;
		if (!bEnemyDemo && FString(FCommandLine::Get()).Contains(TEXT("LAEnemyDemo")) && GetWorld()->GetTimeSeconds() > 8.0)
		{
			bEnemyDemo = true;
			FString Names = TEXT("Digger,Summoner");
			FParse::Value(FCommandLine::Get(), TEXT("LAEnemyDemo="), Names);
			TArray<FString> Parts;
			Names.ParseIntoArray(Parts, TEXT(","));
			for (TActorIterator<ALAEnemyLane> LaneIt(GetWorld()); LaneIt; ++LaneIt)
			{
				ALAEnemyLane* DemoLane = *LaneIt;
				if (!DemoLane->IsGateBlocking())
				{
					continue;
				}
				const float Gate = DemoLane->GetGateAttackDistance();
				UE_LOG(LogTemp, Display, TEXT("EnemyDemo: Weg %s, Tor bei %.0f, Länge %.0f"), *DemoLane->GetName(), Gate, DemoLane->GetLength());
				for (int32 i = 0; i < Parts.Num(); ++i)
				{
					const FString Asset = FString::Printf(TEXT("DA_Duck_%s"), *Parts[i]);
					const ULADuckTypeData* DemoType = LoadObject<ULADuckTypeData>(nullptr, *FString::Printf(TEXT("/Game/LastArrow/Data/Ducks/%s.%s"), *Asset, *Asset));
					if (!DemoType)
					{
						continue;
					}
					const float At = Gate - 900.f - 220.f * float(i);
					const FVector Where = DemoLane->GetLocationAtDistance(At) + FVector(0.0, 0.0, 120.0);
					ALADuckBase::SpawnDuck(GetWorld(), DemoType, DemoLane, 1.f, &Where, At);
				}
				break;
			}
		}
		// -LAFailDemo: zerstört nach 10 s das Herz (Bild des Endbildschirms mit Bestleistung)
		static bool bFailDemo = false;
		if (!bFailDemo && FParse::Param(FCommandLine::Get(), TEXT("LAFailDemo")) && GetWorld()->GetTimeSeconds() > 10.0)
		{
			bFailDemo = true;
			if (const ALAGameState* DemoState = GetWorld()->GetGameState<ALAGameState>())
			{
				if (ALATreasureVault* DemoVault = const_cast<ALATreasureVault*>(DemoState->GetVault()))
				{
					DemoVault->DamageHeart(99999.f);
				}
			}
		}
		// -LAJumpChapter=N: springt nach 6,5 s in Kapitel N (Gebietswechsel und Eigenschaften ansehen)
		static bool bChapterJumped = false;
		int32 JumpChapter = 0;
		if (!bChapterJumped && FParse::Value(FCommandLine::Get(), TEXT("LAJumpChapter="), JumpChapter) && GetWorld()->GetTimeSeconds() > 6.5)
		{
			bChapterJumped = true;
			PlayerOwner->ConsoleCommand(FString::Printf(TEXT("LAChapter %d"), JumpChapter));
		}
		// -LAMineDemo: kauft eine Goldmine (Bilder von der Mine)
		static bool bMineBought = false;
		if (!bMineBought && FParse::Param(FCommandLine::Get(), TEXT("LAMineDemo")) && GetWorld()->GetTimeSeconds() > 6.5)
		{
			bMineBought = true;
			PlayerOwner->ConsoleCommand(TEXT("LAGold 1000"));
			PlayerOwner->ConsoleCommand(TEXT("LABuyMine"));
		}
		// -LAWeaponBuyTest: kauft die erste Waffe, baut sie aus, verkauft sie und schreibt Gold und Stufen ins Log (Test des Händlers; Spielfigur muss am Stand stehen)
		static int32 BuyStep = 0;
		static double BuyTime = 0.0;
		if (FParse::Param(FCommandLine::Get(), TEXT("LAWeaponBuyTest")) && GetWorld()->GetTimeSeconds() > 7.0 && GetWorld()->GetTimeSeconds() - BuyTime > 1.0 && BuyStep < 6)
		{
			BuyTime = GetWorld()->GetTimeSeconds();
			ALAPlayerCharacter* P = const_cast<ALAPlayerCharacter*>(Cast<ALAPlayerCharacter>(GetOwningPawn()));
			const ALAGameState* St = GetWorld()->GetGameState<ALAGameState>();
			if (P && St && St->GetVault())
			{
				UE_LOG(LogTemp, Display, TEXT("WaffenTest %d: Gold %d, Slot1 %s Stufe %d, Slot2 %s Stufe %d"), BuyStep, St->GetVault()->GetGold(),
					P->GetLoadout()->GetSlot(1) ? *P->GetLoadout()->GetSlot(1)->DisplayName.ToString() : TEXT("-"), P->GetLoadout()->GetLevel(1),
					P->GetLoadout()->GetSlot(2) ? *P->GetLoadout()->GetSlot(2)->DisplayName.ToString() : TEXT("-"), P->GetLoadout()->GetLevel(2));
				switch (BuyStep)
				{
				case 0: PlayerOwner->ConsoleCommand(TEXT("LAGold 600")); P->Server_WeaponBuy(0, INDEX_NONE); break;     // Armbrust
				case 1: P->Server_WeaponUpgrade(1); break;
				case 2: P->Server_WeaponBuy(1, INDEX_NONE); break;     // Dreifachschuss
				case 3: P->Server_WeaponBuy(2, 2); break;              // Durchschlag ersetzt Slot 3 (Dreifachschuss)
				case 4: P->Server_WeaponSell(1); break;                // Armbrust verkaufen
				default: break;
				}
				++BuyStep;
			}
		}
		if (FParse::Value(FCommandLine::Get(), TEXT("LAWeaponSelect="), WantedKind) && Bow->IsKindAvailable(WantedKind) && Bow->GetSelectedKind() != WantedKind)
		{
			Bow->SelectKind(WantedKind);
		}
	}
#endif
	const FLASettings& Prefs = ULASettingsSubsystem::Get(this);
	const FLACrosshair Shape = LACrosshair::Compute(Crosshair, Bow->GetCharge(), Bow->IsCharging(), Bow->IsAiming());

	const float CenterX = Canvas->SizeX * 0.5f;
	const float CenterY = Canvas->SizeY * 0.5f;
	const float Thick = Crosshair.Thickness;
	const float Length = Crosshair.TickLength;
	const float Gap = Shape.Gap;

	if (Prefs.bCrosshair)
	{
		DrawRect(Shape.Color, CenterX - Crosshair.DotSize * 0.5f, CenterY - Crosshair.DotSize * 0.5f, Crosshair.DotSize, Crosshair.DotSize);
		DrawRect(Shape.Color, CenterX - Gap - Length, CenterY - Thick * 0.5f, Length, Thick);   // links
		DrawRect(Shape.Color, CenterX + Gap, CenterY - Thick * 0.5f, Length, Thick);            // rechts
		DrawRect(Shape.Color, CenterX - Thick * 0.5f, CenterY - Gap - Length, Thick, Length);   // oben
		DrawRect(Shape.Color, CenterX - Thick * 0.5f, CenterY + Gap, Thick, Length);            // unten
	}

	// Bogenhilfen
	DrawChargeStages(CenterX, CenterY, *Bow);
	if (Bow->IsCharging() && Player->GetAimAssistMode() >= 1)
	{
		DrawRangeMarks(*Bow, CenterX);
		DrawTrajectory(*Bow);
	}
	if (Player->GetAimAssistMode() >= 2 && FParse::Param(FCommandLine::Get(), TEXT("LAAimDebug")))   // grüne Raute nur noch zur Entwicklung
	{
		DrawLeadMarker(*Bow);
	}
	DrawQuiver(*Bow);
	if (Player->IsStatsPanelOpen())
	{
		DrawStatsPanel(*Bow, Player->GetAimAssistMode());
	}

	const float DeltaSeconds = GetWorld()->GetDeltaSeconds();
	MarkerAge += DeltaSeconds;
	DrawHitMarker(CenterX, CenterY);
	if (Prefs.bDamageNumbers)
	{
		DrawDamageNumbers(DeltaSeconds);
	}
}

void ALAHUD::ToggleShop(bool bForce)
{
	ToggleTower(bForce);   // der Händler verkauft nur noch Türme
}

bool ALAHUD::IsShopTyping() const
{
	return ShopScreen && ShopScreen->IsTyping();
}

void ALAHUD::ToggleWeaponShop()
{
	if (ShopScreen)
	{
		if (ShopScreen->IsTyping())
		{
			return;   // im Codefeld wird gerade getippt (ein H darf das Fenster nicht schließen)
		}
		CloseShop();
		return;
	}
	const ALAGameState* State = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
	const APawn* Pawn = GetOwningPawn();
	if (!PlayerOwner || !Pawn || !State || State->IsMenuOpen() || State->IsRoutePending() || PauseScreen || IsTowerOpen())
	{
		return;
	}
	if (!ALAShopBuilding::IsInRange(Pawn->GetActorLocation()))
	{
		return;   // der Waffenhändler steht in der Burg: nur dort öffnet sich das Fenster
	}
	ShopScreen = CreateWidget<ULAShopWidget>(PlayerOwner, ULAShopWidget::StaticClass());
	if (ShopScreen)
	{
		ShopScreen->AddToViewport(26);
	}
}

void ALAHUD::CloseShop()
{
	if (ShopScreen)
	{
		ShopScreen->RemoveFromParent();
		ShopScreen = nullptr;
	}
}

void ALAHUD::HandleHitConfirmed(const FLAHitInfo& HitInfo)
{
	MarkerHit = HitInfo;
	MarkerAge = 0.f;

	if (HitInfo.Damage > 0.f)
	{
		constexpr int32 MaxNumbers = 12;
		if (Numbers.Num() >= MaxNumbers)
		{
			Numbers.RemoveAt(0);
		}
		Numbers.Add({ HitInfo, 0.f });
	}
}

void ALAHUD::DrawHitMarker(float CenterX, float CenterY)
{
	const float Alpha = LAHitFeedback::FadeAlpha(MarkerAge, MarkerDuration);
	if (Alpha <= 0.f)
	{
		return;
	}

	// Vier diagonale Striche um das Fadenkreuz; je härter der Treffer, desto größer
	const LAHitFeedback::FMarkerStyle Style = LAHitFeedback::MarkerStyle(MarkerHit);
	FLinearColor Color = Style.Color;
	Color.A *= Alpha;
	const float Inner = 11.f * Style.Size;
	const float Length = 8.f * Style.Size;
	const float Thickness = 2.f * Style.Size;
	const FVector2D Directions[4] = { FVector2D(-1.f, -1.f), FVector2D(1.f, -1.f), FVector2D(-1.f, 1.f), FVector2D(1.f, 1.f) };
	for (const FVector2D& Direction : Directions)
	{
		const FVector2D Start = FVector2D(CenterX, CenterY) + Direction * Inner;
		const FVector2D End = Start + Direction * Length;
		DrawLine(Start.X, Start.Y, End.X, End.Y, Color, Thickness);
	}
}

void ALAHUD::DrawDamageNumbers(float DeltaSeconds)
{
	for (int32 Index = Numbers.Num() - 1; Index >= 0; --Index)
	{
		FNumber& Number = Numbers[Index];
		Number.Age += DeltaSeconds;
		if (Number.Age >= LAHitFeedback::NumberLifetime)
		{
			Numbers.RemoveAt(Index);
			continue;
		}

		const FVector Screen = Project(Number.Hit.HitLocation);
		if (Screen.Z <= 0.f)
		{
			continue;   // hinter der Kamera
		}
		FLinearColor Color = LAHitFeedback::MarkerStyle(Number.Hit).Color;
		Color.A = LAHitFeedback::NumberAlpha(Number.Age);
		const FString Text = FString::FromInt(FMath::RoundToInt(Number.Hit.Damage));
		DrawText(Text, Color, Screen.X, Screen.Y - 30.f - LAHitFeedback::NumberRisePixels(Number.Age),
			GEngine->GetLargeFont(), LAHitFeedback::NumberScale(Number.Hit));
	}
}

void ALAHUD::HandleGoldChanged(int32 NewGold, int32 Delta)
{
	GoldFlashAge = 0.f;
	GoldFlashDelta = Delta;
}

void ALAHUD::DrawAffixLabels()
{
	ULAEnemyRegistry* Registry = GetWorld() ? GetWorld()->GetSubsystem<ULAEnemyRegistry>() : nullptr;
	const APlayerController* PC = GetOwningPlayerController();
	if (!Registry || !PC || !PC->PlayerCameraManager)
	{
		return;
	}
	const FVector CamLoc = PC->PlayerCameraManager->GetCameraLocation();
	const FVector CamDir = PC->PlayerCameraManager->GetCameraRotation().Vector();
	int32 Drawn = 0;
	for (const ALADuckBase* Duck : Registry->GetDucks())
	{
		if (!Duck || Duck->GetAffixes() == 0 || Duck->IsDying() || Duck->IsHidden() || Drawn >= 30)
		{
			continue;
		}
		const FVector Head = Duck->GetActorLocation() + FVector(0.0, 0.0, 190.0 * Duck->GetBodyScale() + 60.0);
		const FVector ToDuck = Head - CamLoc;
		const double Distance = ToDuck.Size();
		if (Distance > 4500.0 || FVector::DotProduct(ToDuck.GetSafeNormal(), CamDir) < 0.3)
		{
			continue;
		}
		FString Text;
		for (int32 Bit = 0; Bit < LAAffix::Count; ++Bit)
		{
			if (Duck->HasAffix(uint8(1 << Bit)))
			{
				Text += (Text.IsEmpty() ? TEXT("") : TEXT(" · ")) + FString(LAAffix::Name(uint8(1 << Bit)));
			}
		}
		const FVector Screen = Project(Head);
		if (Screen.Z <= 0.f)
		{
			continue;
		}
		float TW = 0.f;
		float TH = 0.f;
		const float Scale = FMath::Clamp(1.5f - float(Distance) / 4500.f, 0.8f, 1.5f);
		GetTextSize(Text, TW, TH, GEngine->GetMediumFont(), Scale);
		FLinearColor Color = LAAffix::MixedColor(Duck->GetAffixes());
		Color.A = FMath::Clamp(1.6f - float(Distance) / 3500.f, 0.6f, 1.f);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f * Color.A), Screen.X - TW * 0.5f - 6.f, Screen.Y - TH - 2.f, TW + 12.f, TH + 4.f);
		DrawText(Text, Color, Screen.X - TW * 0.5f, Screen.Y - TH, GEngine->GetMediumFont(), Scale);
		++Drawn;
	}
}

void ALAHUD::DrawRunStatus()
{
	const ALAGameState* State = GetWorld()->GetGameState<ALAGameState>();
	if (!State || State->GetStepCount() <= 0)
	{
		return;
	}
	const float CenterX = Canvas->SizeX * 0.5f;
	const ELARunPhase Phase = State->GetRunPhase();
	// Beginn einer Welle: Titel-Banner einblenden und die Gegnerzahl für den Balken merken
	const bool bWaveNow = Phase == ELARunPhase::Wave;
	if (bWaveNow && (!bBannerWasWave || BannerStep != State->GetStepIndex()))
	{
		BannerStart = GetWorld()->GetTimeSeconds();
		BannerStep = State->GetStepIndex();
		WaveTotal = 0;
	}
	bBannerWasWave = bWaveNow;
	if (bWaveNow)
	{
		WaveTotal = FMath::Max(WaveTotal, State->GetEnemiesRemaining());
	}
	// Burg ausgebaut: großes goldenes Banner, damit der Sprung (neue Tore, neue Wege) nicht untergeht
	if (State->GetStage() > SeenStage || State->GetChapter() > SeenChapter)
	{
		bStageBannerPending = true;
	}
	// Nach dem Boss kommt zuerst die Kartenwahl: das Banner erscheint erst, wenn die Vorbereitung oder die Welle beginnt
	if (bStageBannerPending && (State->GetRunPhase() == ELARunPhase::Prep || State->GetRunPhase() == ELARunPhase::Wave))
	{
		bStageBannerPending = false;
		StageBannerStart = GetWorld()->GetTimeSeconds();
	}
	SeenStage = State->GetStage();
	SeenChapter = State->GetChapter();
	const float StageAge = GetWorld()->GetTimeSeconds() - StageBannerStart;
	if (StageAge >= 0.f && StageAge < 7.f)
	{
		const float Alpha = FMath::Min(StageAge / 0.5f, 1.f) * (1.f - FMath::Clamp((StageAge - 6.f) / 1.f, 0.f, 1.f));
		const FString Head = TEXT("DAS FORT IST GEFALLEN");
		const FString Sub = State->GetChapter() > 0
			? FString::Printf(TEXT("Neues Gebiet: %s. %s  Burg Stufe %d, %d Tore."), LAArea::Name(State->GetArea()), LAArea::Description(State->GetArea()), State->GetStage() + 1, LALayout::LaneCountForStage(State->GetStage()))
			: FString::Printf(TEXT("Deine Burg wächst: Stufe %d, %d Tore. Mehr Gegner, mehr Gold."), State->GetStage() + 1, LALayout::LaneCountForStage(State->GetStage()));
		float HW = 0.f;
		float HH = 0.f;
		GetTextSize(Head, HW, HH, GEngine->GetLargeFont(), 3.0f);
		float SW = 0.f;
		float SH = 0.f;
		GetTextSize(Sub, SW, SH, GEngine->GetMediumFont(), 1.3f);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f * Alpha), 0.f, Canvas->SizeY * 0.30f - 16.f, Canvas->SizeX, HH + SH + 60.f);
		DrawText(Head, FLinearColor(1.f, 0.8f, 0.2f, Alpha), (Canvas->SizeX - HW) * 0.5f, Canvas->SizeY * 0.30f, GEngine->GetLargeFont(), 3.0f);
		DrawText(Sub, FLinearColor(1.f, 0.96f, 0.82f, Alpha), (Canvas->SizeX - SW) * 0.5f, Canvas->SizeY * 0.30f + HH + 14.f, GEngine->GetMediumFont(), 1.3f);
	}
	const float BannerAge = GetWorld()->GetTimeSeconds() - BannerStart;
	if (bWaveNow && BannerAge >= 0.f && BannerAge < 3.6f)
	{
		const float Alpha = FMath::Min(BannerAge / 0.4f, 1.f) * (1.f - FMath::Clamp((BannerAge - 2.8f) / 0.8f, 0.f, 1.f));
		const FString Title = State->GetStepTitle();
		const FString Count = FString::Printf(TEXT("Schritt %d von %d"), State->GetStepIndex() + 1, State->GetStepCount());
		float TW = 0.f;
		float TH = 0.f;
		GetTextSize(Title, TW, TH, GEngine->GetLargeFont(), 2.2f);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f * Alpha), 0.f, Canvas->SizeY * 0.26f - 14.f, Canvas->SizeX, TH + 70.f);
		DrawText(Title, FLinearColor(1.f, 0.88f, 0.4f, Alpha), (Canvas->SizeX - TW) * 0.5f, Canvas->SizeY * 0.26f, GEngine->GetLargeFont(), 2.2f);
		float CW = 0.f;
		float CH = 0.f;
		GetTextSize(Count, CW, CH, GEngine->GetMediumFont());
		DrawText(Count, FLinearColor(0.85f, 0.85f, 0.95f, Alpha), (Canvas->SizeX - CW) * 0.5f, Canvas->SizeY * 0.26f + TH + 12.f, GEngine->GetMediumFont());
	}
	FString Line = FString::Printf(TEXT("Schritt %d/%d: %s"), State->GetStepIndex() + 1, State->GetStepCount(), *State->GetStepTitle());
	FString Sub;
	FLinearColor SubColor = FLinearColor::White;
	if (Phase == ELARunPhase::Prep)
	{
		if (State->GetPhaseEndTime() > 0.0)
		{
			const double Left = State->GetPhaseEndTime() - GetWorld()->GetTimeSeconds();
			Sub = FString::Printf(TEXT("Vorbereitung: noch %d s   (F = sofort starten)"), FMath::Max(0, FMath::CeilToInt(float(Left))));
		}
		else
		{
			Sub = TEXT("[F]  Nächste Welle starten");
		}
		SubColor = FLinearColor(0.6f, 1.f, 0.7f);
	}
	else if (Phase == ELARunPhase::Wave)
	{
		Sub = FString::Printf(TEXT("Gegner übrig: %d"), State->GetEnemiesRemaining());
		if (State->IsShieldOpen())
		{
			Sub += TEXT("   |   Das Schild ist offen: jetzt schießen!");
		}
		SubColor = FLinearColor(1.f, 0.7f, 0.5f);
	}
	else
	{
		return;   // Belohnung, Shop und Ende zeigt die Oberfläche
	}
	float W = 0.f;
	float H = 0.f;
	GetTextSize(Line, W, H, GEngine->GetLargeFont());
	DrawText(Line, FLinearColor(1.f, 0.9f, 0.5f), CenterX - W * 0.5f, 74.f, GEngine->GetLargeFont());
	GetTextSize(Sub, W, H, GEngine->GetMediumFont());
	DrawText(Sub, SubColor, CenterX - W * 0.5f, 74.f + H + 14.f, GEngine->GetMediumFont());
	if (Phase == ELARunPhase::Wave && WaveTotal > 0)
	{
		// Balken: wie viel von der Welle noch übrig ist (voll = alle noch da)
		const float BarW = 380.f;
		const float BarY = 74.f + H * 2.f + 34.f;
		const float Fill = FMath::Clamp(float(State->GetEnemiesRemaining()) / float(WaveTotal), 0.f, 1.f);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), CenterX - BarW * 0.5f - 3.f, BarY - 3.f, BarW + 6.f, 18.f);
		DrawRect(FLinearColor(FMath::Lerp(0.3f, 0.95f, Fill), FMath::Lerp(0.85f, 0.4f, Fill), 0.2f, 0.9f), CenterX - BarW * 0.5f, BarY, BarW * Fill, 12.f);
	}
	if (Phase == ELARunPhase::Prep && State->GetPhaseEndTime() <= 0.0)
	{
		// Startknopf: auffälliger Kasten um die Aufforderung
		DrawRect(FLinearColor(0.1f, 0.45f, 0.2f, 0.75f), CenterX - W * 0.5f - 18.f, 74.f + H + 6.f, W + 36.f, H + 16.f);
		DrawText(Sub, FLinearColor::White, CenterX - W * 0.5f, 74.f + H + 14.f, GEngine->GetMediumFont());
	}

	// Upgrades des Runs, unten links, nach Seltenheit gefärbt
	if (const ALAPlayerCharacter* Player = Cast<ALAPlayerCharacter>(GetOwningPawn()))
	{
		const ULALoadoutComponent* Loadout = Player->GetLoadout();
		if (Loadout && Loadout->GetUpgrades().Num() > 0)
		{
			float Y = Canvas->SizeY - 28.f - 20.f * Loadout->GetUpgrades().Num();
			DrawText(TEXT("UPGRADES"), FLinearColor(1.f, 0.85f, 0.3f), 28.f, Y - 22.f, GEngine->GetSmallFont(), 1.f);
			for (const FLAOwnedUpgrade& Owned : Loadout->GetUpgrades())
			{
				if (!Owned.Definition)
				{
					continue;
				}
				static const FLinearColor Colors[] = { FLinearColor(0.85f, 0.85f, 0.85f), FLinearColor(0.35f, 0.85f, 0.4f), FLinearColor(0.35f, 0.6f, 1.f), FLinearColor(0.75f, 0.4f, 1.f), FLinearColor(1.f, 0.6f, 0.15f) };
				DrawText(FString::Printf(TEXT("%s x%d: %s"), *Owned.Definition->DisplayName.ToString(), Owned.Stacks, *Owned.Definition->Description.ToString()),
					Colors[int32(Owned.Definition->Rarity)], 28.f, Y, GEngine->GetSmallFont(), 1.f);
				Y += 20.f;
			}
		}
	}
}

void ALAHUD::HandleHeartChanged(float NewHeart, float Delta)
{
	HeartFlashAge = 0.f;
	HeartFlashDelta = Delta;
}

void ALAHUD::DrawGoldBar()
{
	// Oben in der Mitte: Herz des Schlosses als Lebensleiste, daneben der Goldbeutel (Architektur 8)
	const ALAGameState* State = GetWorld()->GetGameState<ALAGameState>();
	ALATreasureVault* Vault = State ? State->GetVault() : nullptr;
	if (!Vault)
	{
		return;
	}
	if (BoundVault.Get() != Vault)
	{
		if (ALATreasureVault* Old = BoundVault.Get())
		{
			Old->OnGoldChanged.RemoveDynamic(this, &ALAHUD::HandleGoldChanged);
			Old->OnHeartChanged.RemoveDynamic(this, &ALAHUD::HandleHeartChanged);
		}
		Vault->OnGoldChanged.AddDynamic(this, &ALAHUD::HandleGoldChanged);
		Vault->OnHeartChanged.AddDynamic(this, &ALAHUD::HandleHeartChanged);
		BoundVault = Vault;
		ShownGold = -1.f;
		ShownHeart = -1.f;
	}

	const float DeltaSeconds = GetWorld()->GetDeltaSeconds();
	HudTime += DeltaSeconds;
	GoldFlashAge += DeltaSeconds;
	HeartFlashAge += DeltaSeconds;

	const float Gold = static_cast<float>(Vault->GetGold());
	const float Heart = Vault->GetHeart();
	const float MaxHeart = FMath::Max(Vault->GetMaxHeart(), 1.f);
	ShownGold = ShownGold < 0.f ? Gold : LAGoldBar::SmoothCount(ShownGold, Gold, DeltaSeconds);
	ShownHeart = ShownHeart < 0.f ? Heart : LAGoldBar::SmoothCount(ShownHeart, Heart, DeltaSeconds);

	const float Ratio = FMath::Clamp(Heart / MaxHeart, 0.f, 1.f);
	const float FillRatio = FMath::Clamp(ShownHeart / MaxHeart, 0.f, 1.f);

	const float Width = 380.f;
	const float Height = 30.f;
	const float Shake = HeartFlashDelta < 0 ? LAGoldBar::ShakeOffset(HeartFlashAge, 0.4f, 8.f) : 0.f;
	const float X = (Canvas->SizeX - Width) * 0.5f + Shake;
	const float Y = 22.f;

	// Herzleiste
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), X - 3.f, Y - 3.f, Width + 6.f, Height + 6.f);
	FLinearColor BarColor = LAGoldBar::HeartColor(Ratio);
	BarColor.A = LAGoldBar::PulseAlpha(Ratio, HudTime);
	DrawRect(BarColor, X, Y, Width * FillRatio, Height);
	const float FlashAlpha = LAHitFeedback::FadeAlpha(HeartFlashAge, 0.4f) * 0.45f;
	if (FlashAlpha > 0.f)
	{
		FLinearColor Flash = LAGoldBar::FlashColor(HeartFlashDelta);
		Flash.A = FlashAlpha;
		DrawRect(Flash, X, Y, Width, Height);
	}

	// Herz-Symbol links neben der Leiste (aus Kästchen), schlägt bei wenig Leben schneller
	{
		static const TCHAR* Pattern[] = { TEXT("0110110"), TEXT("1111111"), TEXT("1111111"), TEXT("0111110"), TEXT("0011100"), TEXT("0001000") };
		const float Beat = 1.f + 0.12f * FMath::Sin(HudTime * (4.f + 8.f * (1.f - Ratio)));
		const float Cell = 4.f * Beat;
		const float IconX = X - 41.f + (34.f - 7.f * Cell) * 0.5f;
		const float IconY = Y + (Height - 6.f * Cell) * 0.5f;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), X - 41.f, Y - 3.f, 34.f, Height + 6.f);
		for (int32 Row = 0; Row < 6; ++Row)
		{
			for (int32 Col = 0; Col < 7; ++Col)
			{
				if (Pattern[Row][Col] == TCHAR('1'))
				{
					DrawRect(FLinearColor(1.f, 0.2f, 0.28f, 1.f), IconX + Col * Cell, IconY + Row * Cell, Cell, Cell);
				}
			}
		}
	}

	// Zahl in der Leiste: Herz / Maximum
	const FString Text = FString::Printf(TEXT("%d / %d"), FMath::CeilToInt(ShownHeart), FMath::RoundToInt(MaxHeart));
	float TextWidth = 0.f;
	float TextHeight = 0.f;
	GetTextSize(Text, TextWidth, TextHeight, GEngine->GetLargeFont(), 1.f);
	const float TextX = X + (Width - TextWidth) * 0.5f;
	const float TextY = Y + (Height - TextHeight) * 0.5f;
	DrawText(Text, FLinearColor(0.f, 0.f, 0.f, 0.9f), TextX + 2.f, TextY + 2.f, GEngine->GetLargeFont(), 1.f);
	DrawText(Text, FLinearColor::White, TextX, TextY, GEngine->GetLargeFont(), 1.f);

	// Goldbeutel rechts neben der Leiste: Münze und Zahl, blitzt bei Gewinn grün und bei Verlust rot
	const float GoldX = X + Width + 22.f - Shake;
	const FString GoldText = FString::Printf(TEXT("%d"), FMath::RoundToInt(ShownGold));
	float GoldW = 0.f;
	float GoldH = 0.f;
	GetTextSize(GoldText, GoldW, GoldH, GEngine->GetLargeFont(), 1.f);
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), GoldX - 3.f, Y - 3.f, GoldW + 58.f, Height + 6.f);
	DrawRect(FLinearColor(1.f, 0.78f, 0.15f, 1.f), GoldX + 2.f, Y + 2.f, 26.f, Height - 4.f);
	DrawRect(FLinearColor(0.85f, 0.55f, 0.05f, 1.f), GoldX + 7.f, Y + 7.f, 16.f, Height - 14.f);
	DrawRect(FLinearColor(1.f, 0.92f, 0.5f, 1.f), GoldX + 11.f, Y + 11.f, 8.f, Height - 22.f);
	FLinearColor GoldColor(1.f, 0.9f, 0.45f, 1.f);
	const float GoldFlash = LAHitFeedback::FadeAlpha(GoldFlashAge, 0.5f);
	if (GoldFlash > 0.f)
	{
		GoldColor = FMath::Lerp(GoldColor, LAGoldBar::FlashColor(GoldFlashDelta), GoldFlash);
	}
	DrawText(GoldText, FLinearColor(0.f, 0.f, 0.f, 0.9f), GoldX + 38.f, Y + (Height - GoldH) * 0.5f + 2.f, GEngine->GetLargeFont(), 1.f);
	DrawText(GoldText, GoldColor, GoldX + 36.f, Y + (Height - GoldH) * 0.5f, GEngine->GetLargeFont(), 1.f);
}

void ALAHUD::DrawGateBars()
{
	// Kleine Lebensleiste über jedem beschädigten Tor, solange es noch steht
	for (TActorIterator<ALADefenseStructure> It(GetWorld()); It; ++It)
	{
		const ALADefenseStructure* Gate = *It;
		const float Percent = Gate->GetHealth()->GetHealthPercent();
		if (Gate->IsDestroyed() || Percent >= 0.999f)
		{
			continue;
		}
		const FVector Screen = Project(Gate->GetActorLocation() + FVector(0.0, 0.0, 330.0));
		if (Screen.Z <= 0.f)
		{
			continue;
		}
		const float Width = 110.f;
		const float Height = 10.f;
		const float X = Screen.X - Width * 0.5f;
		const float Y = Screen.Y;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), X - 2.f, Y - 2.f, Width + 4.f, Height + 4.f);
		DrawRect(LAGateFx::BarColor(Percent), X, Y, Width * Percent, Height);
	}
}

void ALAHUD::DrawGateOverview()
{
	TArray<const ALADefenseStructure*> Gates;
	for (TActorIterator<ALADefenseStructure> It(GetWorld()); It; ++It)
	{
		Gates.Add(*It);
	}
	if (Gates.IsEmpty())
	{
		return;
	}
	// Von links nach rechts in Blickrichtung zum Feind (Norden = +Y rechts)
	Gates.Sort([](const ALADefenseStructure& A, const ALADefenseStructure& B) { return A.GetActorLocation().Y < B.GetActorLocation().Y; });
	const double Now = GetWorld()->GetTimeSeconds();
	const ALAGameState* State = GetWorld()->GetGameState<ALAGameState>();
	bool bAny = State && State->GetRunPhase() == ELARunPhase::Wave;
	for (const ALADefenseStructure* Gate : Gates)
	{
		bAny |= Now - Gate->GetLastDamageTime() < 4.0 || (!Gate->IsDestroyed() && Gate->GetHealth()->GetHealthPercent() < 0.999f);
	}
	if (!bAny)
	{
		return;
	}
	const float CellW = 52.f;
	const float CellH = 44.f;
	const float Gap = 8.f;
	const float X0 = 24.f;
	const float Y0 = 24.f;
	const float PanelW = Gates.Num() * (CellW + Gap) + Gap;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.5f), X0 - 8.f, Y0 - 8.f, PanelW + 16.f, CellH + 44.f);
	DrawText(TEXT("TORE"), FLinearColor(0.9f, 0.9f, 0.95f, 0.9f), X0 + 2.f, Y0 - 2.f, GEngine->GetSmallFont(), 1.f);
	for (int32 Index = 0; Index < Gates.Num(); ++Index)
	{
		const ALADefenseStructure* Gate = Gates[Index];
		const float X = X0 + Gap + Index * (CellW + Gap);
		const float Y = Y0 + 22.f;
		const float Percent = Gate->GetHealth()->GetHealthPercent();
		const bool bDown = Gate->IsDestroyed();
		const bool bAttacked = !bDown && Now - Gate->GetLastDamageTime() < 1.6;
		const float Pulse = bAttacked ? 0.5f + 0.5f * FMath::Sin(float(Now) * 16.f) : 0.f;
		FLinearColor Back = bDown ? FLinearColor(0.08f, 0.08f, 0.08f, 0.9f) : FLinearColor(0.12f, 0.12f, 0.16f, 0.9f);
		Back = FMath::Lerp(Back, FLinearColor(0.85f, 0.1f, 0.1f, 0.95f), Pulse);
		DrawRect(Back, X, Y, CellW, CellH);
		if (!bDown)
		{
			const float FillH = (CellH - 10.f) * FMath::Clamp(Percent, 0.f, 1.f);
			DrawRect(LAGateFx::BarColor(Percent), X + 5.f, Y + CellH - 5.f - FillH, CellW - 10.f, FillH);
		}
		const FString Label = bDown ? TEXT("X") : FString::FromInt(Index + 1);
		DrawText(Label, bDown ? FLinearColor(0.7f, 0.2f, 0.2f) : FLinearColor::White, X + 4.f, Y + 2.f, GEngine->GetSmallFont(), 1.f);
	}
}

// ---------------------------------------------------------------------------------------------
// Bogenhilfen
// ---------------------------------------------------------------------------------------------

namespace
{
	/** Farbe einer Pfeilart für Anzeigen. */
	FLinearColor KindColor(int32 Kind)
	{
		return LABowFeel::EffectOf(LABowFeel::EArrowKind(FMath::Clamp(Kind, 0, 3))).Color;
	}

	const TCHAR* KindName(int32 Kind);

	FLinearColor SlotColor(const ULABowComponent& Bow, int32 Kind)
	{
		const ULAArrowDefinition* Definition = Bow.GetDefinition(Kind);
		return Definition ? Definition->Color : (Bow.HasLoadout() ? FLinearColor(0.3f, 0.3f, 0.3f) : KindColor(Kind));
	}

	FString SlotName(const ULABowComponent& Bow, int32 Kind)
	{
		if (const ULAArrowDefinition* Definition = Bow.GetDefinition(Kind))
		{
			return Definition->DisplayName.ToString();
		}
		return Bow.HasLoadout() ? FString(TEXT("leer")) : FString(KindName(Kind));
	}

	const TCHAR* KindName(int32 Kind)
	{
		switch (Kind)
		{
		case 1: return TEXT("Feuer");
		case 2: return TEXT("Eis");
		case 3: return TEXT("Spreng");
		default: return TEXT("Normal");
		}
	}

	/** Pfeilgeschwindigkeit und Schwerkraftfaktor bei Spannung Charge. */
	void BallisticsAt(const FLABowStats& Stats, float Charge, float& OutSpeed, float& OutGravity)
	{
		OutSpeed = FMath::Lerp(Stats.MinSpeed, Stats.MaxSpeed, Charge);
		OutGravity = FMath::Lerp(Stats.MinGravity, Stats.MaxGravity, Charge);
	}
}

void ALAHUD::DrawChargeStages(float CenterX, float CenterY, const ULABowComponent& Bow)
{
	// Vier Rasten unter dem Fadenkreuz; sie füllen sich mit der Spannung, die letzte leuchtet und pulsiert
	const int32 Stage = Bow.GetChargeStage();
	if (Stage < 0)
	{
		return;
	}
	const float Size = 9.f;
	const float Gap = 5.f;
	const float Total = LABowFeel::StageCount * Size + (LABowFeel::StageCount - 1) * Gap;
	const float X0 = CenterX - Total * 0.5f;
	const float Y = CenterY + 52.f;
	const float Pulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 14.f);
	for (int32 Index = 0; Index < LABowFeel::StageCount; ++Index)
	{
		const float X = X0 + Index * (Size + Gap);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), X - 2.f, Y - 2.f, Size + 4.f, Size + 4.f);
		if (Index <= Stage)
		{
			FLinearColor Color = FMath::Lerp(FLinearColor(1.f, 1.f, 1.f, 0.95f), FLinearColor(1.f, 0.82f, 0.15f, 1.f), float(Index) / (LABowFeel::StageCount - 1));
			if (Stage == LABowFeel::StageCount - 1)
			{
				Color = FMath::Lerp(Color, FLinearColor(1.f, 0.95f, 0.5f, 1.f), Pulse);
			}
			DrawRect(Color, X, Y, Size, Size);
		}
	}
	if (Stage == LABowFeel::StageCount - 1)
	{
		// Volltreffer-Zone: Aufleuchten um das Fadenkreuz
		DrawRect(FLinearColor(1.f, 0.85f, 0.2f, 0.10f + 0.12f * Pulse), CenterX - 26.f, CenterY - 26.f, 52.f, 52.f);
	}
}

void ALAHUD::DrawRangeMarks(const ULABowComponent& Bow, float CenterX)
{
	APlayerController* PC = GetOwningPlayerController();
	if (!PC)
	{
		return;
	}
	FVector CamLoc;
	FRotator CamRot;
	PC->GetPlayerViewPoint(CamLoc, CamRot);
	const FVector Forward = CamRot.Vector();

	float Speed = 0.f;
	float Gravity = 0.f;
	BallisticsAt(Bow.GetStats(), Bow.GetCharge(), Speed, Gravity);

	// Wo landet ein Pfeil auf 30, 60 und 90 m, wenn man genau auf den Punkt in dieser Entfernung zielt? Darunter, um den Fall.
	for (const int32 Meters : { 30, 60, 90 })
	{
		const float Distance = Meters * 100.f;
		const float Drop = LABallistics::FlatDrop(Distance, Speed, Gravity);
		const FVector Screen = Project(CamLoc + Forward * Distance + FVector(0.f, 0.f, -Drop));
		if (Screen.Z <= 0.f || Screen.Y > Canvas->SizeY - 30.f)
		{
			continue;
		}
		DrawLine(CenterX - 10.f, Screen.Y, CenterX + 10.f, Screen.Y, FLinearColor(1.f, 1.f, 1.f, 0.85f), 2.f);
		DrawText(FString::Printf(TEXT("%d"), Meters), FLinearColor(1.f, 1.f, 1.f, 0.85f), CenterX + 16.f, Screen.Y - 8.f, GEngine->GetSmallFont(), 1.f);
	}
}

void ALAHUD::DrawTrajectory(const ULABowComponent& Bow)
{
	APlayerController* PC = GetOwningPlayerController();
	if (!PC)
	{
		return;
	}
	FVector CamLoc;
	FRotator CamRot;
	PC->GetPlayerViewPoint(CamLoc, CamRot);

	float Speed = 0.f;
	float Gravity = 0.f;
	BallisticsAt(Bow.GetStats(), Bow.GetCharge(), Speed, Gravity);
	// Der Pfeil startet an der Mündung, fliegt aber zum Zielpunkt: Die Vorschau startet deshalb an der Kamera in Blickrichtung
	const TArray<FVector> Arc = LABowFeel::SimulateArc(CamLoc + CamRot.Vector() * 80.f, CamRot.Vector(), Speed, Gravity, LABallistics::MaxRange, 0.04f);

	FCollisionQueryParams Params(SCENE_QUERY_STAT(BowPreview), false, GetOwningPawn());
	FVector2D Previous = FVector2D::ZeroVector;
	bool bHavePrevious = false;
	for (int32 Index = 1; Index < Arc.Num(); ++Index)
	{
		FHitResult Hit;
		const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Arc[Index - 1], Arc[Index], ECC_Visibility, Params);
		const FVector Point = bHit ? Hit.ImpactPoint : Arc[Index];
		const FVector Screen = Project(Point);
		if (Screen.Z > 0.f)
		{
			const FVector2D Current(Screen.X, Screen.Y);
			const float Fade = 1.f - float(Index) / Arc.Num() * 0.7f;
			if (bHavePrevious && (Index % 2 == 0))   // gestrichelt
			{
				DrawLine(Previous.X, Previous.Y, Current.X, Current.Y, FLinearColor(1.f, 0.92f, 0.5f, 0.55f * Fade), 2.f);
			}
			Previous = Current;
			bHavePrevious = true;
			if (bHit)
			{
				// Aufschlagpunkt als kleiner Ring aus vier Strichen
				DrawLine(Current.X - 9.f, Current.Y, Current.X + 9.f, Current.Y, FLinearColor(1.f, 0.4f, 0.2f, 0.9f), 2.f);
				DrawLine(Current.X, Current.Y - 9.f, Current.X, Current.Y + 9.f, FLinearColor(1.f, 0.4f, 0.2f, 0.9f), 2.f);
			}
		}
		if (bHit)
		{
			break;
		}
	}
}

void ALAHUD::DrawLeadMarker(const ULABowComponent& Bow)
{
	APlayerController* PC = GetOwningPlayerController();
	if (!PC)
	{
		return;
	}
	FVector CamLoc;
	FRotator CamRot;
	PC->GetPlayerViewPoint(CamLoc, CamRot);
	const FVector Forward = CamRot.Vector();

	// Das Ziel, das dem Fadenkreuz am nächsten ist (bis 12 Grad Abstand, in Reichweite)
	ALADuckBase* Best = nullptr;
	float BestCos = FMath::Cos(FMath::DegreesToRadians(12.f));
	for (TActorIterator<ALADuckBase> It(GetWorld()); It; ++It)
	{
		ALADuckBase* Duck = *It;
		if (!IsValid(Duck) || Duck->IsDying() || !Duck->IsShootable())
		{
			continue;
		}
		const FVector To = (Duck->GetActorLocation() - CamLoc);
		const float Distance = To.Size();
		if (Distance > LABallistics::MaxRange || Distance < 100.f)
		{
			continue;
		}
		const float Cos = FVector::DotProduct(Forward, To / Distance);
		if (Cos > BestCos)
		{
			BestCos = Cos;
			Best = Duck;
		}
	}
	if (!Best)
	{
		return;
	}

	// Beim Spannen mit der aktuellen Spannung, sonst für den vollen Zug
	float Speed = 0.f;
	float Gravity = 0.f;
	BallisticsAt(Bow.GetStats(), Bow.IsCharging() ? Bow.GetCharge() : 1.f, Speed, Gravity);
	const FVector Chest = Best->GetActorLocation() + FVector(0.f, 0.f, 40.f);
	const LABowFeel::FLead Lead = LABowFeel::ComputeLead(CamLoc, Speed, Gravity, Chest, Best->GetVelocity());
	const FVector Screen = Project(Lead.AimPoint);
	if (Screen.Z <= 0.f)
	{
		return;
	}
	// Raute: dorthin zielen, dann trifft der Pfeil das laufende Ziel
	const float R = 11.f;
	const FLinearColor Color(0.35f, 1.f, 0.55f, 0.95f);
	DrawLine(Screen.X, Screen.Y - R, Screen.X + R, Screen.Y, Color, 2.f);
	DrawLine(Screen.X + R, Screen.Y, Screen.X, Screen.Y + R, Color, 2.f);
	DrawLine(Screen.X, Screen.Y + R, Screen.X - R, Screen.Y, Color, 2.f);
	DrawLine(Screen.X - R, Screen.Y, Screen.X, Screen.Y - R, Color, 2.f);
	DrawText(FString::Printf(TEXT("%.0f m"), FVector::Dist(CamLoc, Chest) / 100.f), Color, Screen.X + R + 6.f, Screen.Y - 7.f, GEngine->GetSmallFont(), 1.f);
}

void ALAHUD::DrawQuiver(const ULABowComponent& Bow)
{
	// Pfeilarten als vier Felder unten rechts; das gewählte ist hell umrahmt
	const int32 SlotCount = Bow.GetKindCount();
	const float SlotW = SlotCount > 3 ? 74.f : 112.f;
	const float SlotH = 46.f;
	const float Gap = 8.f;
	const float X0 = Canvas->SizeX - (SlotW * SlotCount + Gap * (SlotCount - 1)) - 28.f;
	const float Y0 = Canvas->SizeY - SlotH - 56.f;
	const int32 Selected = Bow.GetSelectedKind();
	const float Pulse = 0.5f + 0.5f * FMath::Sin(GetWorld()->GetTimeSeconds() * 10.f);
	const bool bAmmo = Bow.IsAmmoEnabled();
	for (int32 Kind = 0; Kind < SlotCount; ++Kind)
	{
		const float X = X0 + Kind * (SlotW + Gap);
		const bool bAvailable = Bow.IsKindAvailable(Kind);
		const bool bMagazine = bAvailable && Bow.UsesMagazine(Kind);
		const bool bAffordable = bAvailable && (bMagazine || !bAmmo || LABowFeel::CanAfford(float(Bow.GetArrowsLeft()), Bow.GetKindCost(Kind)));
		FLinearColor Color = SlotColor(Bow, Kind);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), X, Y0, SlotW, SlotH);
		DrawRect(FLinearColor(Color.R, Color.G, Color.B, bAffordable ? 0.9f : 0.25f), X + 6.f, Y0 + SlotH - 12.f, SlotW - 12.f, 4.f);
		if (Kind == Selected)
		{
			const FLinearColor Frame(1.f, 1.f, 1.f, 0.95f);
			DrawRect(Frame, X - 2.f, Y0 - 2.f, SlotW + 4.f, 2.f);
			DrawRect(Frame, X - 2.f, Y0 + SlotH, SlotW + 4.f, 2.f);
			DrawRect(Frame, X - 2.f, Y0, 2.f, SlotH);
			DrawRect(Frame, X + SlotW, Y0, 2.f, SlotH);
		}
		const FLinearColor Text = bAffordable ? FLinearColor::White : FLinearColor(0.6f, 0.6f, 0.6f, 0.8f);
		DrawText(FString::Printf(TEXT("%d %s"), Kind + 1, *SlotName(Bow, Kind)), Text, X + 7.f, Y0 + 5.f, GEngine->GetSmallFont(), 1.f);
		if (bAvailable)
		{
			const int32 Cost = Bow.GetKindCost(Kind);
			DrawText(bMagazine ? FString::Printf(TEXT("%d / %d"), Bow.GetMagRounds(Kind), Bow.GetMagSize(Kind)) : FString::Printf(TEXT("%d Pfeil%s"), Cost, Cost == 1 ? TEXT("") : TEXT("e")),
				FLinearColor(Text.R, Text.G, Text.B, 0.75f), X + 7.f, Y0 + 20.f, GEngine->GetSmallFont(), 0.9f);
		}
	}

	if (Bow.UsesMagazine(Selected))
	{
		// Gewehr: das Magazin ersetzt den Köcher
		const int32 Rounds = Bow.GetMagRounds(Selected);
		const int32 Size = FMath::Max(Bow.GetMagSize(Selected), 1);
		const float BarW = SlotW * SlotCount + Gap * (SlotCount - 1);
		const float Y = Y0 + SlotH + 8.f;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), X0, Y, BarW, 14.f);
		const bool bReload = Bow.IsReloading();
		FLinearColor Fill = bReload ? FLinearColor(0.4f, 0.7f, 1.f, 0.9f) : (Rounds <= 6 ? FLinearColor(1.f, 0.25f, 0.2f, 0.9f) : FLinearColor(0.95f, 0.8f, 0.3f, 0.9f));
		DrawRect(Fill, X0 + 2.f, Y + 2.f, (BarW - 4.f) * (bReload ? 1.f : FMath::Clamp(float(Rounds) / float(Size), 0.f, 1.f)), 10.f);
		DrawText(bReload ? FString(TEXT("NACHLADEN ...")) : FString::Printf(TEXT("Magazin %d / %d"), Rounds, Size), bReload ? FLinearColor(0.5f, 0.8f, 1.f) : FLinearColor::White, X0, Y + 18.f, GEngine->GetSmallFont(), 1.f);
	}
	else if (bAmmo)
	{
		const int32 Left = Bow.GetArrowsLeft();
		const int32 Max = Bow.GetMaxArrows();
		const float BarW = SlotW * SlotCount + Gap * (SlotCount - 1);
		const float Y = Y0 + SlotH + 8.f;
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.55f), X0, Y, BarW, 14.f);
		FLinearColor Fill = Left <= 3 ? FLinearColor(1.f, 0.25f, 0.2f, 0.9f) : FLinearColor(0.95f, 0.8f, 0.3f, 0.9f);
		if (Left <= 3)
		{
			Fill.A = 0.5f + 0.5f * Pulse;
		}
		DrawRect(Fill, X0 + 2.f, Y + 2.f, (BarW - 4.f) * FMath::Clamp(float(Left) / FMath::Max(Max, 1), 0.f, 1.f), 10.f);
		const FString Count = Left <= 0 ? FString(TEXT("KÖCHER LEER")) : FString::Printf(TEXT("%d / %d Pfeile"), Left, Max);
		DrawText(Count, Left <= 0 ? FLinearColor(1.f, 0.3f, 0.25f, 0.5f + 0.5f * Pulse) : FLinearColor::White, X0, Y + 18.f, GEngine->GetSmallFont(), 1.f);
	}
}

void ALAHUD::DrawStatsPanel(const ULABowComponent& Bow, int32 AimAssistMode)
{
	const FLABowStats& Stats = Bow.GetStats();
	const float Full = Stats.BaseDamage * Stats.FullChargeDamageMul * Stats.FullChargeBonus;
	const float X = 28.f;
	float Y = 120.f;
	const float W = 330.f;
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.65f), X - 10.f, Y - 10.f, W, 330.f);
	auto Line = [&](const FString& Text, const FLinearColor& Color = FLinearColor::White)
	{
		DrawText(Text, Color, X, Y, GEngine->GetMediumFont(), 1.f);
		Y += 21.f;
	};
	Line(TEXT("BOGEN"), FLinearColor(1.f, 0.85f, 0.3f));
	Line(FString::Printf(TEXT("Schaden: Schnellschuss %.0f, voll %.0f, Kopf voll %.0f"), Stats.BaseDamage, Full, Full * 2.f));
	Line(FString::Printf(TEXT("Spannen: %.2f s, Nachladen %.2f s"), Stats.ChargeTime, Stats.FireInterval));
	Line(FString::Printf(TEXT("Reichweite: %.0f m, Fall auf 60 m: %.1f m (voll)"), LABallistics::MaxRange / 100.f, LABallistics::FlatDrop(6000.f, Stats.MaxSpeed, Stats.MaxGravity) / 100.f));
	Line(FString::Printf(TEXT("Köcher: %d Pfeile, +%.1f pro Sekunde, +%.0f pro Abschuss"), Bow.GetMaxArrows(), Stats.ArrowRegenPerSecond, Stats.KillRefund));
	Y += 6.f;
	Line(FString::Printf(TEXT("PFEILE (1-%d, Q/E, Mausrad)"), Bow.GetKindCount()), FLinearColor(1.f, 0.85f, 0.3f));
	for (int32 Kind = 0; Kind < Bow.GetKindCount(); ++Kind)
	{
		if (const ULAArrowDefinition* Definition = Bow.GetDefinition(Kind))
		{
			Line(FString::Printf(TEXT("%s: %s"), *Definition->DisplayName.ToString(), *Definition->Description.ToString()), Definition->Color);
		}
		else if (!Bow.HasLoadout())
		{
			Line(FString(KindName(Kind)), SlotColor(Bow, Kind));
		}
	}
	Y += 6.f;
	const TCHAR* Mode = AimAssistMode == 0 ? TEXT("aus") : (AimAssistMode == 1 ? TEXT("Flugbahn und Marken") : TEXT("Flugbahn, Marken und Vorhalt"));
	Line(FString::Printf(TEXT("Zielhilfe (G): %s"), Mode), FLinearColor(0.7f, 1.f, 0.8f));
}

void ALAHUD::HandleEscape()
{
	if (TowerScreen || CommandScreen)
	{
		CloseTower();
	}
	else if (PauseScreen)
	{
		ClosePause();
	}
	else if (ShopScreen)
	{
		CloseShop();
	}
	else
	{
		OpenPause();
	}
}

void ALAHUD::OpenPause(int32 SettingsTab)
{
	const ALAGameState* State = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
	if (PauseScreen || !PlayerOwner || (State && State->IsMenuOpen()))
	{
		return;
	}
	PauseScreen = CreateWidget<ULAPauseWidget>(PlayerOwner, ULAPauseWidget::StaticClass());
	if (PauseScreen)
	{
		// Im Einzelspiel steht die Zeit still, solange das Pausenmenü offen ist; Anhalten und Fortsetzen macht allein das HUD (sofort, ohne auf das Widget zu warten)
		if (GetWorld()->GetNetMode() == NM_Standalone)
		{
			UGameplayStatics::SetGamePaused(GetWorld(), true);
		}
		PauseScreen->AddToViewport(40);
		if (SettingsTab >= 0)
		{
			PauseScreen->ShowSettings(SettingsTab);
		}
	}
}

void ALAHUD::ClosePause()
{
	if (PauseScreen)
	{
		LAUiInput::Release(PlayerOwner, PauseScreen);   // sofort, nicht erst wenn das Widget wirklich zerstört wird
		PauseScreen->RemoveFromParent();
		PauseScreen = nullptr;
	}
	if (GetWorld() && GetWorld()->GetNetMode() == NM_Standalone)
	{
		UGameplayStatics::SetGamePaused(GetWorld(), false);
	}
}

void ALAHUD::ToggleTower(bool bForce)
{
	if (CommandScreen || TowerScreen)
	{
		CloseTower();
		return;
	}
	const ALAGameState* State = GetWorld() ? GetWorld()->GetGameState<ALAGameState>() : nullptr;
	const APawn* Pawn = GetOwningPawn();
	if (!PlayerOwner || !Pawn || !State || State->IsMenuOpen() || State->IsRoutePending() || PauseScreen || ShopScreen)
	{
		return;
	}
	OpenTowerCommand(ALATowerSite::FindNearest(GetWorld(), Pawn->GetActorLocation(), LATower::UseDistance));
}

void ALAHUD::OpenTowerCommand(ALATowerSite* Preselect)
{
	const ALAGameState* State = GetWorld()->GetGameState<ALAGameState>();
	// Kamera: gerade von oben über dem Vorfeld, so hoch, dass auch die äußersten Plätze der ausgebauten Burg ins Bild passen
	const int32 Stage = State ? State->GetStage() : 0;
	const double HalfWidth = LALayout::GateY(1 + FMath::Clamp(Stage, 0, LALayout::MaxStage)) + 1100.0;
	const double Height = FMath::Max(6500.0, 1.15 * HalfWidth / FMath::Tan(FMath::DegreesToRadians(40.0)));
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	ACameraActor* Camera = GetWorld()->SpawnActor<ACameraActor>(FVector(-6900.0, 0.0, Height), FRotator(-89.5, 0.0, 0.0), Params);
	if (Camera)
	{
		Camera->GetCameraComponent()->SetFieldOfView(80.f);
		Camera->GetCameraComponent()->bConstrainAspectRatio = false;
		TowerCamera = Camera;
		PlayerOwner->SetViewTargetWithBlend(Camera, 0.7f, VTBlend_EaseInOut, 2.f, false);
	}
	GetWorldTimerManager().ClearTimer(TowerCameraTimer);
	CommandScreen = CreateWidget<ULATowerCommandWidget>(PlayerOwner, ULATowerCommandWidget::StaticClass());
	if (CommandScreen)
	{
		CommandScreen->AddToViewport(26);
	}
	if (Preselect)
	{
		SelectTowerSite(Preselect);
	}
}

void ALAHUD::SelectTowerSite(ALATowerSite* Site)
{
	if (!Site || !PlayerOwner)
	{
		return;
	}
	if (CommandScreen)
	{
		CommandScreen->SetSelected(Site);
	}
	if (!TowerScreen)
	{
		TowerScreen = CreateWidget<ULATowerWidget>(PlayerOwner, ULATowerWidget::StaticClass());
		if (TowerScreen)
		{
			TowerScreen->AddToViewport(27);
		}
	}
	if (TowerScreen)
	{
		TowerScreen->SetSite(Site);
	}
}

void ALAHUD::CloseTower()
{
	const bool bWasOpen = TowerScreen || CommandScreen;
	if (TowerScreen)
	{
		TowerScreen->RemoveFromParent();
		TowerScreen = nullptr;
	}
	if (CommandScreen)
	{
		CommandScreen->RemoveFromParent();
		CommandScreen = nullptr;
	}
	if (bWasOpen && PlayerOwner)
	{
		// Zurück in die Augen der Spielfigur; die Kamera darf nach der Überblendung verschwinden
		if (APawn* Pawn = PlayerOwner->GetPawn())
		{
			PlayerOwner->SetViewTargetWithBlend(Pawn, 0.5f, VTBlend_EaseInOut, 2.f, false);
		}
		GetWorldTimerManager().SetTimer(TowerCameraTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (ACameraActor* Camera = TowerCamera.Get())
			{
				Camera->Destroy();
			}
		}), 0.8f, false);
	}
}

void ALAHUD::DrawTowerPrompt()
{
	// Der Händler bedient die Türme (siehe [R]-Hinweis am Stand); an den Plätzen selbst gibt es keinen Hinweis mehr
}
