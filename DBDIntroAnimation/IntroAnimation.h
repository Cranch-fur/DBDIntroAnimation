#pragma once
#include <chrono>

#include "Utilities.h"
#include "GameThread.h"






class IntroAnimation
{
private:
	enum class E_Phase
	{
		Idle,
		Intro,
		KillerCameraSettle,
		KillerCameraMove,
		SurvivorCameraSettle
	};

	static inline const std::wstring thirdPersonKillerCommandLineArgument = L"-thirdPersonKiller";
	static inline bool thirdPersonKiller = false;

	static inline const ULONGLONG tickIntervalMs = 10;
	static inline const ULONGLONG matchCheckIntervalMs = 100;
	static inline const ULONGLONG cameraSettleCheckMs = 100;
	static inline const ULONGLONG hudWidgetsRefreshMs = 500;
	static inline const float cameraInterpSpeed = 6.0f;
	static inline const float maxCameraDeltaTime = 0.05f;
	static inline const int32_t maxInputRestoreAttempts = 256;

	static inline const int32_t defaultIntroDurationInSeconds = 10;
	static inline int32_t introDurationInSeconds = 0;
	static inline bool hasHandledIntro = false;

	static inline E_Phase phase = E_Phase::Idle;
	static inline bool isKiller = false;
	static inline SDK::UWorld* introWorld = nullptr;
	static inline SDK::APlayerController* playerController = nullptr;
	static inline SDK::ADBDPlayer* dbdPlayer = nullptr;

	static inline ULONGLONG lastMatchCheckTick = 0;
	static inline ULONGLONG introEndTick = 0;
	static inline ULONGLONG cameraSettleCheckTick = 0;
	static inline SDK::FVector cameraSettleCheckLocation = SDK::FVector();
	static inline std::chrono::steady_clock::time_point lastCameraMoveTime = {};

	static inline std::vector<SDK::UCoreHudRootWidget*> hudWidgets;
	static inline ULONGLONG lastHudWidgetsRefreshTick = 0;

	static bool IsIntroAnimationExpected();
	static void StartIntro();
	static void HoldIntroState(ULONGLONG now);
	static bool HasCameraSettled(SDK::UCameraComponent* camera, ULONGLONG now);
	static bool MoveKillerCamera(SDK::UCameraComponent* camera);
	static void RestoreInput();
	static void FinishIntro();
	static void ResetIntro();
	static void Tick();


public:
	static void Init();
};
