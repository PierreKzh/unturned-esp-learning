#include <Windows.h>
#include <iostream>
#include <tlhelp32.h>
#include <cstdlib>
#include <vector>
#include <thread>
#include <chrono>


constexpr wchar_t GAME_NAME[] = L"Unturned";
constexpr wchar_t GAME_PROCESS[] = L"Unturned.exe";


template <typename T>
T ReadMemoryFromOffset(DWORD PID, DWORD64 Address, DWORD64* offsets, size_t offsetsNumber) {
	DWORD64 currentResultAddr;
	DWORD64 currentBaseAddr = Address;
	HANDLE hProcess;
	T value;

	hProcess = OpenProcess(PROCESS_ALL_ACCESS, 0, PID);

	for (size_t i = 0; i < offsetsNumber; i++) {
		if (i == offsetsNumber - 1) {
			ReadProcessMemory(hProcess, (LPCVOID)(currentBaseAddr + offsets[i]), &value, sizeof(T), nullptr);
		}
		else {
			ReadProcessMemory(hProcess, (LPCVOID)(currentBaseAddr + offsets[i]), &currentResultAddr, sizeof(DWORD64), nullptr);
			//std::cout << std::hex << currentBaseAddr << " + " << std::hex << offsets[i] << " = " << std::hex << currentResultAddr << std::endl;
		}
		currentBaseAddr = currentResultAddr;
	}

	return value;
}

void CreateConsole() {
	AllocConsole();
	FILE* f;
	f = freopen("CONOUT$", "w", stdout);
	f = freopen("CONIN$", "r", stdin);
	f = freopen("CONOUT$", "w", stderr);
}


struct Vector3 {
	float x, y, z;

	Vector3 operator-(const Vector3& other) const {
		return { x - other.x, y - other.y, z - other.z };
	}

	Vector3 operator*(const Vector3& other) const {
		return { x * other.x, y * other.y, z * other.z };
	}
};

struct Player {
	wchar_t* name;
	Vector3 position;
	bool is_dead;
};

struct Matrix4 {
	float m[4][4];
};


class ProcessReader {
public:
	ProcessReader(const wchar_t* processName) {
		this->processName = processName;

		FindProcessID();
		std::wcout << "Process ID for " << this->processName << " : " << processID << std::endl;		
	}

	DWORD GetPID() {
		return processID;
	}

	DWORD64 GetBaseAddr(const wchar_t* moduleName) {
		FindModuleBaseAddress(moduleName);
		std::wcout << "Module base address for " << moduleName << " : " << std::hex << moduleBaseAddr << std::endl;

		return moduleBaseAddr;
	}

private:
	const wchar_t* processName;
	DWORD processID = 0;
	DWORD64 moduleBaseAddr = 0;

	void FindProcessID() {
		HANDLE hProcessSnapshot;
		PROCESSENTRY32W PE32;

		hProcessSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
		if (hProcessSnapshot == INVALID_HANDLE_VALUE) {
			std::cout << "[E] <CreateToolhelp32Snapshot> Invalid handle" << std::endl;
		}
		PE32.dwSize = sizeof(PROCESSENTRY32W);
		if (!Process32FirstW(hProcessSnapshot, &PE32)) {
			std::cout << "[E] <Process32First> Error" << GetLastError() << std::endl;
			CloseHandle(hProcessSnapshot);
		}
		do {
			if (wcscmp(processName, PE32.szExeFile) == 0) {
				processID = PE32.th32ProcessID;
				break;
			}
		} while (Process32NextW(hProcessSnapshot, &PE32));
		CloseHandle(hProcessSnapshot);
	}

	DWORD64 FindModuleBaseAddress(const wchar_t* moduleName) {
		HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, processID);

		if (hSnap != INVALID_HANDLE_VALUE) {
			MODULEENTRY32W modEntry;
			modEntry.dwSize = sizeof(modEntry);

			if (Module32FirstW(hSnap, &modEntry)) {
				do {
					if (!_wcsicmp(moduleName, modEntry.szModule)) {
						moduleBaseAddr = (DWORD64)modEntry.modBaseAddr;
						break;
					}
				} while (Module32NextW(hSnap, &modEntry));
			}
		}
		CloseHandle(hSnap);
		return moduleBaseAddr;
	}
};

class PlayersUpdater {
public:
	std::vector<Player> playersVector;

	PlayersUpdater(DWORD PID, DWORD64 baseAddr) {
		this->baseAddr = baseAddr;
		this->PID = PID;

		Update();
	}

	void Update() {
		DWORD64 playersNumberOffsets[] = { 0x01B39E08, 0xD0, 0x8, 0xC0, 0x320, 0x2E4, 0x8, 0x18 };
		playersVector.clear();

		playersNumber = ReadMemoryFromOffset<int>(PID, baseAddr, playersNumberOffsets, 8);
		//std::cout << playersNumber << std::endl;

		for (int i = 0; i < playersNumber; i++) {
			Player currentPlayer;
			DWORD64 playerPositionOffsets[] = { 0x01B39E08, 0xD0, 0x8, 0xC0, 0x320, 0x2E4, 0x8, 0x10, 0x20 + i * 8, 0x30, 0x78, 0x114 };
			DWORD64 playerIsDeadOffsets[] = { 0x01B39E08, 0xD0, 0x8, 0xC0, 0x320, 0x2E4, 0x8, 0x10, 0x20 + i * 8, 0x30, 0x60, 0xC8 };

			currentPlayer.position = ReadMemoryFromOffset<Vector3>(PID, baseAddr, playerPositionOffsets, 12);
			//std::cout << currentPlayer.position.x << " " << currentPlayer.position.y << " " << currentPlayer.position.z << std::endl;
			currentPlayer.is_dead = ReadMemoryFromOffset<bool>(PID, baseAddr, playerIsDeadOffsets, 12);
			//std::cout << currentPlayer.is_dead << std::endl;

			playersVector.push_back(currentPlayer);
		}

	}

	const std::vector<Player>& GetPlayers() {
		return playersVector;
	}

	int GetPlayersNumber() {
		return playersNumber;
	}

private:
	DWORD PID;
	DWORD64 baseAddr;
	int playersNumber;
};

class ESPRender {
public:
	ESPRender(HINSTANCE hInstance, DWORD PID, DWORD64 moduleBaseAddr, const std::vector<Player>& playersVector, int playersNumber) : playersVector(playersVector) {
		this->PID = PID;
		this->moduleBaseAddr = moduleBaseAddr;
		this->playersNumber = playersNumber;

		//BuildWindow(hInstance);
		std::wcout << "[I] Window created" << std::endl;
	}

private:
	DWORD PID;
	DWORD64 moduleBaseAddr;
	const std::vector<Player>& playersVector;
	int playersNumber;

	static LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
		switch (uMsg) {
		case WM_PAINT: {
			PAINTSTRUCT ps;
			HDC hdc = BeginPaint(hwnd, &ps);

			// Définir la couleur de fond transparent
			HBRUSH hBrush = CreateSolidBrush(RGB(0, 120, 215));
			FillRect(hdc, &ps.rcPaint, hBrush);
			DeleteObject(hBrush);

			// Dessiner un rectangle rouge (seulement les bords) au centre
			HPEN hPen = CreatePen(PS_SOLID, 5, RGB(255, 0, 0)); // Bordures rouges de 5px
			HGDIOBJ hOldPen = SelectObject(hdc, hPen);
			HGDIOBJ hOldBrush = SelectObject(hdc, GetStockObject(NULL_BRUSH)); // Pas de remplissage

			RECT rect;
			GetClientRect(hwnd, &rect);

			// Définir les dimensions du rectangle rouge (plus petit que la fenêtre)
			int margin = 50; // Distance entre le rectangle et les bords de la fenêtre
			Rectangle(hdc, rect.left + margin, rect.top + margin, rect.right - margin, rect.bottom - margin);

			SelectObject(hdc, hOldPen);
			SelectObject(hdc, hOldBrush);
			DeleteObject(hPen);

			EndPaint(hwnd, &ps);
			return 0;
		}
		case WM_CLOSE:
			DestroyWindow(hwnd);
			return 0;
		case WM_DESTROY:
			PostQuitMessage(0);
			return 0;
		}
		return DefWindowProc(hwnd, uMsg, wParam, lParam);
	}

	// Fonction pour suivre la position de calc.exe
	static void FollowGame(HWND overlay) {
		HWND game = nullptr;

		while (true) {
			// Trouver la fenêtre de la calculatrice
			game = FindWindow(NULL, GAME_NAME);
			if (game) {
				RECT rect;
				GetWindowRect(game, &rect);

				// Ajuster la fenêtre en fonction de calc.exe
				SetWindowPos(overlay, HWND_TOPMOST, rect.left, rect.top,
					rect.right - rect.left, rect.bottom - rect.top,
					SWP_SHOWWINDOW);
			}
			std::this_thread::sleep_for(std::chrono::milliseconds(100)); // Mise à jour toutes les 100ms
		}
	}

	void BuildWindow(HINSTANCE hInstance) {
		const wchar_t CLASS_NAME[] = L"TransparentOverlay";

		WNDCLASS wc = {};
		wc.lpfnWndProc = WindowProc;
		wc.hInstance = hInstance;
		wc.lpszClassName = CLASS_NAME;

		RegisterClass(&wc);

		HWND hwnd = CreateWindowEx(
			WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST,
			CLASS_NAME, L"Overlay Transparent",
			WS_POPUP,
			100, 100, 300, 300,
			nullptr, nullptr, hInstance, nullptr
		);

		// Définir la transparence (opacité réglée à 180/255)
		SetLayeredWindowAttributes(hwnd, RGB(0, 120, 215), 180, LWA_ALPHA);

		// Lancer le suivi de calc.exe dans un thread
		std::thread tracker(FollowGame, hwnd);
		tracker.detach();

		MSG msg = {};
		while (GetMessage(&msg, nullptr, 0, 0)) {
			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}
	}

	public: Matrix4 ReadViewMatrix() {
		DWORD64 viewMatrixOffsets[] = { 0x00913658, 0x48, 0x20, 0x380, 0x398, 0x2E4, 0x0, 0x64 - 0x44 }; //0x34
		//DWORD64 viewMatrixOffsets[] = { 0x01A7B580, 0x0, 0x48, 0x30, 0x88, 0x28, 0x68, 0x254 - 0x18};
		Matrix4 viewMatrix;

		viewMatrix = ReadMemoryFromOffset<Matrix4>(PID, moduleBaseAddr, viewMatrixOffsets, 8);
		printf("+-------------------------------+\n");
		for (int i = 0; i < 4; i++) {
			printf("|");
			for (int j = 0; j < 4; j++) {
				printf(" %7.2f ", viewMatrix.m[i][j]);  // Affichage aligné
			}
			printf("|\n");
		}
		printf("+-------------------------------+\n");

		return viewMatrix;
	}

	public: void WorldToScreen() {
		Vector3 positionRelative;
		Vector3 camera;
		Matrix4 viewMatrix;

		positionRelative = playersVector[0].position - playersVector[1].position;
		std::cout << playersVector[0].position.x << " - " << playersVector[1].position.x << " = " << positionRelative.x << std::endl;

		viewMatrix = ReadViewMatrix();

		camera.x = viewMatrix.m[0][0] * positionRelative.x + viewMatrix.m[1][0] * positionRelative.y + viewMatrix.m[2][0] * positionRelative.z;
		camera.y = viewMatrix.m[0][1] * positionRelative.x + viewMatrix.m[1][1] * positionRelative.y + viewMatrix.m[2][1] * positionRelative.z;
		camera.z = viewMatrix.m[0][2] * positionRelative.x + viewMatrix.m[1][2] * positionRelative.y + viewMatrix.m[2][2] * positionRelative.z;

		std::cout << "camX : " << camera.x << "camY : " << camera.y << "camZ : " << camera.z << std::endl;
	}
};


INT APIENTRY WinMain(HINSTANCE hInstance, HINSTANCE, PSTR cmd_line, INT cmd_show) {
	if (strstr(cmd_line, "/console")) {
		CreateConsole();
	}
	std::cout << "[I] Pogram started" << std::endl;

	if (!(FindWindow(nullptr, GAME_NAME) != nullptr)) {
		std::cout << "[E] Game is not started" << std::endl;
		system("pause");
		return 1;
	}
	else {

		ProcessReader Unturned(GAME_PROCESS);
		PlayersUpdater UnturnedPlayers(Unturned.GetPID(), Unturned.GetBaseAddr(L"UnityPlayer.dll"));

		for (size_t i = 0; i < UnturnedPlayers.playersVector.size(); i++) {
			std::cout << "Player " << i << " position: " << UnturnedPlayers.playersVector[i].position.x << " " << UnturnedPlayers.playersVector[i].position.y << " " << UnturnedPlayers.playersVector[i].position.z << std::endl;
			std::cout << "Player " << i << " is_dead: " << UnturnedPlayers.playersVector[i].is_dead << std::endl;
		}

		ESPRender UnturnedESP(hInstance, Unturned.GetPID(), Unturned.GetBaseAddr(L"mono-2.0-bdwgc.dll"), UnturnedPlayers.GetPlayers(), UnturnedPlayers.GetPlayersNumber());

		while (true) {
			UnturnedPlayers.Update();
			UnturnedESP.WorldToScreen();
			Sleep(500);
		}
	}

	return 0;
}