#pragma once

// Called by the injector after LoadLibraryW returns (avoids loader lock).
extern "C" __declspec(dllexport) void StartAgent();
extern "C" __declspec(dllexport) void StopAgent();
