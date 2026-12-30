// Survey only. Replaces the tool of samples/cpp/build-extension: a build operation that
// leaves one copy of itself running, to prove that Soup reports it.
#include <iostream>
#ifdef _WIN32
#include <windows.h>
#else
#include <unistd.h>
#endif

int main(int argc, char **argv) {
#ifdef _WIN32
	(void)argv;
	if (argc > 1) {
		Sleep(30000);
		return 0;
	}
	char path[MAX_PATH];
	GetModuleFileNameA(nullptr, path, MAX_PATH);
	char arguments[] = "tool stay";
	STARTUPINFOA startup = {};
	startup.cb = sizeof(startup);
	PROCESS_INFORMATION process = {};
	if (!CreateProcessA(
			path, arguments, nullptr, nullptr, FALSE, 0, nullptr, nullptr, &startup, &process))
		return 1;
	std::cout << "Left behind " << process.dwProcessId << std::endl;
#else
	(void)argc;
	(void)argv;
	auto child = fork();
	if (child == 0) {
		sleep(30);
		_exit(0);
	}
	std::cout << "Left behind " << child << std::endl;
#endif
	return 0;
}
