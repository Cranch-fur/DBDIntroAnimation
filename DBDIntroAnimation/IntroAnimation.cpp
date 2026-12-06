#include "IntroAnimation.h"






void IntroAnimation::PlayIntroAnimation()
{
    SDK::UWorld* world = SDK::UWorld::GetWorld();
    if (world == nullptr)
        return;

    SDK::APlayerController* playerController = SDK::UGameplayStatics::GetPlayerController(world, 0);
    if (playerController == nullptr)
        return;

    SDK::ACharacter* character = SDK::UGameplayStatics::GetPlayerCharacter(world, 0);
    if (character == nullptr || character->IsA(SDK::ADBDPlayer::StaticClass()) == false)
        return;

    SDK::ADBDPlayer* dbdPlayer = static_cast<SDK::ADBDPlayer*>(character);
    SDK::ADBDPlayerState* dbdPlayerState = static_cast<SDK::ADBDPlayerState*>(playerController->PlayerState);
    SDK::EPlayerRole playerRole = dbdPlayerState->GetGameRole();

    printf("[DBDIntroAnimation] Starting intro sequence threads...\n");

    /* Continuously hide HUD while the intro is playing. */
    std::atomic<bool> hideHud(true);
    std::thread hideHudThread([&]() 
        {
            while (hideHud.load()) 
            {
                Utilities::Game::SetHUDVisibility(world, false);
                Sleep(10);
            }
        }
    );

    /* Continuously block user inputs to prevent moving during intro. */
    std::atomic<bool> disableInputs(true);
    std::thread disableInputsThread([&]() 
        {
            while (disableInputs.load()) 
            {
                if (playerController != nullptr) 
                {
                    playerController->SetIgnoreMoveInput(true);
                    playerController->SetIgnoreLookInput(true);
                    if (dbdPlayer != nullptr)
                        dbdPlayer->DisableInput(playerController);
                }
                Sleep(10);
            }
        }
    );

    if (playerRole == SDK::EPlayerRole::VE_Slasher)
    {
        printf("[DBDIntroAnimation] Slasher (Killer) intro sequence\n");
        Utilities::Game::SetBotsPaused(world, true);

        /* Force third-person perspective for the killer during the intro. */
        std::atomic<bool> thirdPerson(true);
        std::thread thirdPersonThread([&]() 
            {
                while (thirdPerson.load()) 
                {
                    if (dbdPlayer != nullptr) 
                    {
                        dbdPlayer->SetFirstPersonModelEnabled(true, true);
                        dbdPlayer->SetFirstPersonModelEnabled(false, false);
                    }
                    Sleep(10);
                }
            }
        );

        static const float cameraInterpSpeed = 6.0f;

        SDK::FVector cameraTargetLocation = SDK::FVector();
        SDK::FRotator cameraTargetRotation = SDK::FRotator();

        Sleep(introDurationInSeconds * 1000);

        bool cameraAnimationHasStarted = false;
        auto lastTime = std::chrono::high_resolution_clock::now();

        while (true)
        {
            if (dbdPlayer != nullptr && dbdPlayer->Camera != nullptr)
            {
                SDK::UCameraComponent* cameraReference = dbdPlayer->Camera;

                SDK::FVector cameraLocation = cameraReference->RelativeLocation;
                SDK::FRotator cameraRotation = cameraReference->RelativeRotation;

                auto currentTime = std::chrono::high_resolution_clock::now();
                float deltaTime = std::chrono::duration<float>(currentTime - lastTime).count();
                lastTime = currentTime;

                if (deltaTime > 0.05f)
                    deltaTime = 0.05f;

                if (cameraAnimationHasStarted == false)
                {
                    Sleep(100);
                    if (cameraReference != nullptr && SDK::UKismetMathLibrary::EqualEqual_VectorVector(cameraReference->RelativeLocation, cameraLocation, 1.0f))
                    {
                        if (thirdPersonKiller)
                            break;
                        else
                        {
                            cameraAnimationHasStarted = true;
                            lastTime = std::chrono::high_resolution_clock::now();
                            continue;
                        }
                    }
                }
                else
                {
                    bool desiredLocationReached = SDK::UKismetMathLibrary::EqualEqual_VectorVector(cameraLocation, cameraTargetLocation, 1.0f);
                    bool desiredRotationReached = SDK::UKismetMathLibrary::EqualEqual_RotatorRotator(cameraRotation, cameraTargetRotation, 1.0f);

                    if (cameraReference != nullptr && !desiredLocationReached)
                    {
                        cameraReference->RelativeLocation = SDK::UKismetMathLibrary::VInterpTo(cameraLocation, cameraTargetLocation, deltaTime, cameraInterpSpeed);
                    }

                    if (cameraReference != nullptr && !desiredRotationReached)
                    {
                        cameraReference->RelativeRotation = SDK::UKismetMathLibrary::RInterpTo(cameraRotation, cameraTargetRotation, deltaTime, cameraInterpSpeed);
                    }

                    if (cameraReference != nullptr && desiredLocationReached && desiredRotationReached)
                    {
                        cameraReference->RelativeLocation = cameraTargetLocation;
                        cameraReference->RelativeRotation = cameraTargetRotation;
                        break;
                    }
                    Sleep(1);
                }
            }
            else break;
        }

        printf("[DBDIntroAnimation] Slasher intro finished. Restoring inputs and HUD...\n");

        /* Clean up threads and restore HUD. */
        hideHud.store(false);
        hideHudThread.join();
        Utilities::Game::SetHUDVisibility(world, true);

        /* Restore input. */
        disableInputs.store(false);
        disableInputsThread.join();
        while ((dbdPlayer && playerController) && (dbdPlayer->bBlockInput || playerController->IsMoveInputIgnored() || playerController->IsLookInputIgnored()))
        {
            dbdPlayer->EnableInput(playerController);
            playerController->SetIgnoreMoveInput(false);
            playerController->SetIgnoreLookInput(false);
        }

        /* Restore first-person perspective. */
        thirdPerson.store(false);
        thirdPersonThread.join();

        if (thirdPersonKiller)
            dbdPlayer->SetFirstPersonModelEnabled(false, false);
        else
            dbdPlayer->SetFirstPersonModelEnabled(true, true);

        Utilities::Game::SetBotsPaused(world, false);
    }
    else // Survivor Logic.
    {
        printf("[DBDIntroAnimation] Survivor (Singleplayer / Bots only) intro sequence\n");
        Utilities::Game::E_MatchPopulationType matchPopulationType = Utilities::Game::GetMatchPopulationType(world);
        if (matchPopulationType == Utilities::Game::E_MatchPopulationType::SinglePlayer || matchPopulationType == Utilities::Game::E_MatchPopulationType::BotsOnly)
        {
            Utilities::Game::SetBotsPaused(world, true);

            Sleep(introDurationInSeconds * 1000);

            /* Wait for the camera to settle. */
            while (true)
            {
                if (dbdPlayer != nullptr && dbdPlayer->Camera != nullptr)
                {
                    SDK::UCameraComponent* cameraReference = dbdPlayer->Camera;
                    SDK::FVector cameraLocation = cameraReference->RelativeLocation;

                    Sleep(100);
                    if (cameraReference != nullptr && SDK::UKismetMathLibrary::EqualEqual_VectorVector(cameraReference->RelativeLocation, cameraLocation, 1.0f))
                    {
                        break;
                    }
                }
            }

            printf("[DBDIntroAnimation] Survivor intro finished. Restoring state...\n");

            hideHud.store(false);
            hideHudThread.join();
            Utilities::Game::SetHUDVisibility(world, true);

            disableInputs.store(false);
            disableInputsThread.join();

            while ((dbdPlayer && playerController) && (dbdPlayer->bBlockInput || playerController->IsMoveInputIgnored() || playerController->IsLookInputIgnored()))
            {
                dbdPlayer->EnableInput(playerController);
                playerController->SetIgnoreMoveInput(false);
                playerController->SetIgnoreLookInput(false);
            }

            Utilities::Game::SetBotsPaused(world, false);
        }
        else
        {
            /* For multiplayer, we don't need to manipulate bots or camera time. */
            printf("[DBDIntroAnimation] Survivor (Multiplayer) match, cleaning up local override\n");

            hideHud.store(false);
            hideHudThread.join();
            Utilities::Game::SetHUDVisibility(world, true);

            disableInputs.store(false);
            disableInputsThread.join();
        }
    }
}

bool IntroAnimation::IsIntroAnimatinExpected()
{
	SDK::UWorld* world = SDK::UWorld::GetWorld();
	if (world == nullptr)
		return false;

	if (Utilities::Game::IsInMatch(world) == false)
		return false;

	SDK::APlayerController* playerController = SDK::UGameplayStatics::GetPlayerController(world, 0);
	if (playerController == nullptr || playerController->HasAuthority() == false)
		return false;

	if (playerController->PlayerState == nullptr || playerController->PlayerState->IsA(SDK::ADBDPlayerState::StaticClass()) == false)
		return false;

	SDK::ADBDPlayerState* dbdPlayerState = static_cast<SDK::ADBDPlayerState*>(playerController->PlayerState);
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





DWORD WINAPI IntroAnimation::ThreadSafeWorker()
{
	printf("[DBDIntroAnimation] ThreadSafeWorker() is now entering the loop\n");

	while (true)
	{
		EXCEPTION_POINTERS* exceptionInfo = nullptr;

		__try
		{
			SDK::UWorld* world = SDK::UWorld::GetWorld();
			if (world != nullptr && (Utilities::Game::IsInMatch(world) == false))
			{
                if (hasHandledIntro) // Check prevents spamming printf every 100ms.
                {
                    printf("[DBDIntroAnimation] Match ended, hasHandledIntro = false\n");
                    hasHandledIntro = false;
                }
			}

			if ((hasHandledIntro == false) && IsIntroAnimatinExpected())
			{
                printf("[DBDIntroAnimation] Match starting! Expected Intro Duration: %d seconds\n", introDurationInSeconds);

				PlayIntroAnimation();
				hasHandledIntro = true;
			}

			Sleep(100);
		}
		__except (exceptionInfo = GetExceptionInformation(), EXCEPTION_EXECUTE_HANDLER)
		{
			if (exceptionInfo)
			{
				void* crashAddress = exceptionInfo->ExceptionRecord->ExceptionAddress;
				DWORD exceptionCode = exceptionInfo->ExceptionRecord->ExceptionCode;

				HMODULE hModule = GetModuleHandle(nullptr);
				uintptr_t baseAddress = (uintptr_t)hModule;
				uintptr_t relativeOffset = (uintptr_t)crashAddress - baseAddress;

				printf("[DBDIntroAnimation] FATAL ERROR / CRASH in %s\n", __FUNCSIG__);
				printf("[DBDIntroAnimation] Exception Code:   0x%08X\n", exceptionCode);
				printf("[DBDIntroAnimation] Absolute Address: 0x%llX\n", (unsigned long long)crashAddress);
				printf("[DBDIntroAnimation] Module Base:      0x%llX\n", (unsigned long long)baseAddress);
				printf("[DBDIntroAnimation] Relative Offset:  0x%llX\n", (unsigned long long)relativeOffset);
			}

			printf("[DBDIntroAnimation] Restarting loop in 3 seconds...\n");
			Sleep(3000);
		}
	}

	return 0;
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

    printf("[DBDIntroAnimation] Starting ThreadSafeWorker()...\n");
	CreateThread(0, 0, (LPTHREAD_START_ROUTINE)ThreadSafeWorker, 0, 0, 0);
}