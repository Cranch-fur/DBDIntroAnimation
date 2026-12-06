#pragma once
#include <thread>
#include <chrono>

#include "Utilities.h"






class IntroAnimation
{
private:
	static inline const std::wstring thirdPersonKillerCommandLineArgument = L"-thirdPersonKiller";
	static inline bool thirdPersonKiller = false;

	static inline const int32_t defaultIntroDurationInSeconds = 10;
	static inline int32_t introDurationInSeconds = 0;
	static inline bool hasHandledIntro = false;

	static void PlayIntroAnimation();
	static bool IsIntroAnimatinExpected();

	static DWORD WINAPI ThreadSafeWorker();


public:
	static void Init();
};

