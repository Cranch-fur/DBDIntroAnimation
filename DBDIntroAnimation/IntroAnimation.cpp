#include "IntroAnimation.h"






bool IntroAnimation::IsIntroAnimationExpected()
{
	SDK::UWorld* world = SDK::UWorld::GetWorld();
	if (world == nullptr)
		return false;

	if (Utilities::Game::IsInMatch(world) == false)
		return false;

	SDK::APlayerController* localPlayerController = SDK::UGameplayStatics::GetPlayerController(world, 0);
	if (localPlayerController == nullptr || localPlayerController->HasAuthority() == false)
		return false;

	if (localPlayerController->PlayerState == nullptr || localPlayerController->PlayerState->IsA(SDK::ADBDPlayerState::StaticClass()) == false)
		return false;

	SDK::ADBDPlayerState* dbdPlayerState = static_cast<SDK::ADBDPlayerState*>(localPlayerController->PlayerState);
	if (dbdPlayerState->GetGameRole() != SDK::EPlayerRole::VE_Slasher && dbdPlayerState->GetGameRole() != SDK::EPlayerRole::VE_Camper)
		return false;

	SDK::AGameStateBase* gameState = SDK::UGameplayStatics::GetGameState(world);
	if (gameState == nullptr || gameState->IsA(SDK::ADBDGameState::StaticClass()) == false)
		return false;

	SDK::ADBDGameState* dbdGameState = static_cast<SDK::ADBDGameState*>(gameState);
	if (dbdGameState->_levelReadyToPlay == false)
		return false;

	introDurationInSeconds = (dbdGameState->_introDuration == 0.0f)
		? defaultIntroDurationInSeconds
		: static_cast<int32_t>(dbdGameState->_introDuration);

	return true;
}

void IntroAnimation::StartIntro()
{
	SDK::UWorld* world = SDK::UWorld::GetWorld();
	SDK::APlayerController* localPlayerController = SDK::UGameplayStatics::GetPlayerController(world, 0);
	SDK::ACharacter* character = SDK::UGameplayStatics::GetPlayerCharacter(world, 0);
	if (localPlayerController == nullptr || character == nullptr || character->IsA(SDK::ADBDPlayer::StaticClass()) == false)
		return;

	SDK::ADBDPlayerState* dbdPlayerState = static_cast<SDK::ADBDPlayerState*>(localPlayerController->PlayerState);
	isKiller = (dbdPlayerState->GetGameRole() == SDK::EPlayerRole::VE_Slasher);

	if (isKiller)
		printf("[DBDIntroAnimation] Slasher (Killer) intro sequence\n");
	else
	{
		Utilities::Game::E_MatchPopulationType matchPopulationType = Utilities::Game::GetMatchPopulationType(world);
		if (matchPopulationType != Utilities::Game::E_MatchPopulationType::SinglePlayer && matchPopulationType != Utilities::Game::E_MatchPopulationType::BotsOnly)
		{
			printf("[DBDIntroAnimation] Survivor (Multiplayer) match, no intro sequence\n");
			return;
		}
		printf("[DBDIntroAnimation] Survivor (Singleplayer / Bots only) intro sequence\n");
	}

	introWorld = world;
	playerController = localPlayerController;
	dbdPlayer = static_cast<SDK::ADBDPlayer*>(character);
	introEndTick = GetTickCount64() + static_cast<ULONGLONG>(introDurationInSeconds) * 1000;
	lastHudWidgetsRefreshTick = 0;
	phase = E_Phase::Intro;

	Utilities::Game::SetBotsPaused(world, true);
	HoldIntroState(GetTickCount64());
}

/* Every tick until the intro ends: the game keeps restoring the HUD, input and first person view on its own. */
void IntroAnimation::HoldIntroState(ULONGLONG now)
{
	if (now - lastHudWidgetsRefreshTick >= hudWidgetsRefreshMs)
	{
		hudWidgets = Utilities::Game::GetHUDWidgets(introWorld);
		lastHudWidgetsRefreshTick = now;
	}
	Utilities::Game::SetHUDVisibility(hudWidgets, false);

	/* The ignore flags are counters, raising them only while they're off keeps RestoreInput() short. */
	if (playerController->IsMoveInputIgnored() == false)
		playerController->SetIgnoreMoveInput(true);
	if (playerController->IsLookInputIgnored() == false)
		playerController->SetIgnoreLookInput(true);
	dbdPlayer->DisableInput(playerController);

	if (isKiller)
	{
		dbdPlayer->SetFirstPersonModelEnabled(true, true);
		dbdPlayer->SetFirstPersonModelEnabled(false, false);
	}
}

/* True once the camera hasn't moved for cameraSettleCheckMs. */
bool IntroAnimation::HasCameraSettled(SDK::UCameraComponent* camera, ULONGLONG now)
{
	if (cameraSettleCheckTick == 0)
	{
		cameraSettleCheckLocation = camera->RelativeLocation;
		cameraSettleCheckTick = now;
		return false;
	}

	if (now - cameraSettleCheckTick < cameraSettleCheckMs)
		return false;

	if (SDK::UKismetMathLibrary::EqualEqual_VectorVector(camera->RelativeLocation, cameraSettleCheckLocation, 1.0f))
		return true;

	cameraSettleCheckLocation = camera->RelativeLocation;
	cameraSettleCheckTick = now;
	return false;
}

/* One interpolation step towards the first person camera position, true once it's reached. */
bool IntroAnimation::MoveKillerCamera(SDK::UCameraComponent* camera)
{
	const SDK::FVector cameraTargetLocation = SDK::FVector();
	const SDK::FRotator cameraTargetRotation = SDK::FRotator();

	std::chrono::steady_clock::time_point currentTime = std::chrono::steady_clock::now();
	float deltaTime = (std::min)(std::chrono::duration<float>(currentTime - lastCameraMoveTime).count(), maxCameraDeltaTime);
	lastCameraMoveTime = currentTime;

	SDK::FVector cameraLocation = camera->RelativeLocation;
	SDK::FRotator cameraRotation = camera->RelativeRotation;

	bool desiredLocationReached = SDK::UKismetMathLibrary::EqualEqual_VectorVector(cameraLocation, cameraTargetLocation, 1.0f);
	bool desiredRotationReached = SDK::UKismetMathLibrary::EqualEqual_RotatorRotator(cameraRotation, cameraTargetRotation, 1.0f);

	if (desiredLocationReached && desiredRotationReached)
	{
		camera->RelativeLocation = cameraTargetLocation;
		camera->RelativeRotation = cameraTargetRotation;
		return true;
	}

	if (desiredLocationReached == false)
		camera->RelativeLocation = SDK::UKismetMathLibrary::VInterpTo(cameraLocation, cameraTargetLocation, deltaTime, cameraInterpSpeed);

	if (desiredRotationReached == false)
		camera->RelativeRotation = SDK::UKismetMathLibrary::RInterpTo(cameraRotation, cameraTargetRotation, deltaTime, cameraInterpSpeed);

	return false;
}

void IntroAnimation::RestoreInput()
{
	for (int32_t attempt = 0; attempt < maxInputRestoreAttempts; attempt++)
	{
		if (dbdPlayer->bBlockInput == false && playerController->IsMoveInputIgnored() == false && playerController->IsLookInputIgnored() == false)
			return;

		dbdPlayer->EnableInput(playerController);
		playerController->SetIgnoreMoveInput(false);
		playerController->SetIgnoreLookInput(false);
	}

	printf("[DBDIntroAnimation] Input is still blocked after %d attempts\n", maxInputRestoreAttempts);
}

void IntroAnimation::FinishIntro()
{
	printf("[DBDIntroAnimation] %s intro finished, restoring inputs and HUD...\n", isKiller ? "Slasher" : "Survivor");

	Utilities::Game::SetHUDVisibility(introWorld, true);
	RestoreInput();

	if (isKiller)
		dbdPlayer->SetFirstPersonModelEnabled(thirdPersonKiller == false, thirdPersonKiller == false);

	Utilities::Game::SetBotsPaused(introWorld, false);
	ResetIntro();
}

void IntroAnimation::ResetIntro()
{
	phase = E_Phase::Idle;
	introWorld = nullptr;
	playerController = nullptr;
	dbdPlayer = nullptr;
	cameraSettleCheckTick = 0;
	hudWidgets.clear();
}

/* Runs on the game thread. */
void IntroAnimation::Tick()
{
	ULONGLONG now = GetTickCount64();

	if (phase == E_Phase::Idle)
	{
		if (now - lastMatchCheckTick < matchCheckIntervalMs)
			return;
		lastMatchCheckTick = now;

		SDK::UWorld* world = SDK::UWorld::GetWorld();
		if (hasHandledIntro && world != nullptr && Utilities::Game::IsInMatch(world) == false)
		{
			printf("[DBDIntroAnimation] Match ended, hasHandledIntro = false\n");
			hasHandledIntro = false;
		}

		if (hasHandledIntro == false && IsIntroAnimationExpected())
		{
			printf("[DBDIntroAnimation] Match starting! Expected Intro Duration: %d seconds\n", introDurationInSeconds);
			hasHandledIntro = true;
			StartIntro();
		}
		return;
	}

	/* The match was left during the intro, its objects are gone and there's nothing to restore. */
	if (SDK::UWorld::GetWorld() != introWorld || Utilities::Game::IsObjectAlive(dbdPlayer) == false || Utilities::Game::IsObjectAlive(playerController) == false)
	{
		printf("[DBDIntroAnimation] Match left during the intro\n");
		ResetIntro();
		return;
	}

	HoldIntroState(now);
	SDK::UCameraComponent* camera = dbdPlayer->Camera;

	switch (phase)
	{
		case E_Phase::Intro:
			if (now >= introEndTick)
			{
				cameraSettleCheckTick = 0;
				phase = isKiller ? E_Phase::KillerCameraSettle : E_Phase::SurvivorCameraSettle;
			}
			break;

		case E_Phase::KillerCameraSettle:
			if (camera == nullptr)
				FinishIntro();
			else if (HasCameraSettled(camera, now))
			{
				if (thirdPersonKiller)
					FinishIntro();
				else
				{
					lastCameraMoveTime = std::chrono::steady_clock::now();
					phase = E_Phase::KillerCameraMove;
				}
			}
			break;

		case E_Phase::KillerCameraMove:
			if (camera == nullptr || MoveKillerCamera(camera))
				FinishIntro();
			break;

		case E_Phase::SurvivorCameraSettle:
			if (camera == nullptr || HasCameraSettled(camera, now))
				FinishIntro();
			break;

		default:
			break;
	}
}




void IntroAnimation::Init()
{
	printf("[DBDIntroAnimation] Starting initialization sequence...\n");
	while (Utilities::Game::IsInitialized() == false)
	{
		Sleep(10);
	}

	printf("[DBDIntroAnimation] Game is initialized, looking up command line...\n");
	std::vector<std::wstring> processArguments = Utilities::CommandLine::GetArgumentsUtf16();
	for (std::wstring& arg : processArguments)
	{
		if (Utilities::String::StartsWith(arg, thirdPersonKillerCommandLineArgument))
		{
			wprintf(L"[DBDIntroAnimation] Found command line argument \"%ls\"\n", arg.c_str());
			printf("[DBDIntroAnimation] thirdPersonKiller = true\n");
			thirdPersonKiller = true;
		}
	}

	printf("[DBDIntroAnimation] Hooking the game thread...\n");
	if (GameThread::Install(Tick, tickIntervalMs) == false)
		printf("[DBDIntroAnimation] Couldn't hook the game thread, intro animations are disabled\n");
}
