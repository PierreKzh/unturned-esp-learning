#include <Windows.h>
#include <iostream>
#include <tlhelp32.h>
#include <cstdlib>
#include <vector>
#include <thread>
#include <chrono>
#include <shellscalingapi.h>
#include <array>

#pragma comment(lib, "Shcore.lib")


constexpr wchar_t GAME_NAME[] = L"Unturned";
constexpr wchar_t GAME_PROCESS[] = L"Unturned.exe";
constexpr wchar_t PROGRAM_NAME[] = L"utn2dh";
const int REFRESH_RATE = 50; //ms
bool IS_RUNNING = true;


template <typename T>
T ReadMemoryFromOffset(DWORD PID, DWORD64 Address, DWORD64* offsets, size_t offsetsNumber) {
	DWORD64 currentResultAddr;
	DWORD64 currentBaseAddr = Address;
	HANDLE hProcess;
	T value;
	bool rpm_return;

	hProcess = OpenProcess(PROCESS_ALL_ACCESS, 0, PID);

	for (size_t i = 0; i < offsetsNumber; i++) {
		if (i == offsetsNumber - 1) {
			rpm_return = ReadProcessMemory(hProcess, (LPCVOID)(currentBaseAddr + offsets[i]), &value, sizeof(T), nullptr);
		}
		else {
			rpm_return = ReadProcessMemory(hProcess, (LPCVOID)(currentBaseAddr + offsets[i]), &currentResultAddr, sizeof(DWORD64), nullptr);
			//std::cout << std::hex << currentBaseAddr << " + " << std::hex << offsets[i] << " = " << std::hex << currentResultAddr << std::endl;
		}
		if (!rpm_return) std::cerr << "[E] Error reading memory (code: " << GetLastError() << ")" << std::endl;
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


struct Vector2 {
	float x, y;
};

struct Vector3 {
	float x, y, z;

	Vector3 operator-(const Vector3& other) const {
		return { x - other.x, y - other.y, z - other.z };
	}

	Vector3 operator*(const Vector3& other) const {
		return { x * other.x, y * other.y, z * other.z };
	}
};

struct Vector4 {
	float x, y, z, w;

	Vector4 operator/(float scalar) const {
		return { x / scalar, y / scalar, z / scalar, w / scalar };
	}
};

struct Player {
	wchar_t* name;
	Vector3 position;
	bool is_dead;
	DWORD64 steamID;
};

struct Matrix4 {
	float m[4][4];
};


namespace ProcessReader {
	DWORD PID = 0;
	bool isProcessRunning = false;
	bool isStateChanged = true;
	const wchar_t* processName;

	void Init(const wchar_t* processName);
	void Refresh();
	DWORD64 GetBaseAddr(const wchar_t* moduleName);
	bool FindProcessID(const wchar_t* processName);
	DWORD64 FindModuleBaseAddress(const wchar_t* moduleName);

	void Init(const wchar_t* _processName) {
		processName = _processName;

		isProcessRunning = FindProcessID(processName);
	}

	void Refresh() {
		bool _isProcessRunning;

		_isProcessRunning = FindProcessID(processName);
		if (!isProcessRunning and _isProcessRunning) {
			isStateChanged = true;
		}
		else {
			if (isProcessRunning and !_isProcessRunning) {
				isStateChanged = true;
			}
			else isStateChanged = false;
		}

		isProcessRunning = _isProcessRunning;
	}

	DWORD64 GetBaseAddr(const wchar_t* moduleName) {
		DWORD64 moduleBaseAddr = FindModuleBaseAddress(moduleName);
		std::wcout << "[D] Module base address for " << moduleName << " : " << std::hex << moduleBaseAddr << std::endl;

		return moduleBaseAddr;
	}

	bool FindProcessID(const wchar_t* processName) {
		HANDLE hProcessSnapshot;
		PROCESSENTRY32W PE32;
		bool processFinded;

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
				PID = PE32.th32ProcessID;
				//std::wcout << "PID defined before :  " << PE32.th32ProcessID << std::endl;
				//std::wcout << "PID defined :  " << PID << std::endl;
				processFinded = true;
				break;
			}
			processFinded = false;
		} while (Process32NextW(hProcessSnapshot, &PE32));
		CloseHandle(hProcessSnapshot);

		return processFinded;
	}

	DWORD64 FindModuleBaseAddress(const wchar_t* moduleName) {
		DWORD64 moduleBaseAddr;
		HANDLE hSnap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, PID);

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

namespace PlayersUpdater {
	DWORD PID;
	DWORD64 baseAddr;
	std::vector<Player> playersVector;
	int playersNumber = 0;

	void Init(DWORD _PID, DWORD64 _baseAddr);
	void Update();

	void Init(DWORD _PID, DWORD64 _baseAddr) {
		PID = _PID;
		baseAddr = _baseAddr;
	}

	void Update() {
		DWORD64 playersNumberOffsets[] = { 0x01B39E08, 0xD0, 0x8, 0xC0, 0x320, 0x2E4, 0x8, 0x18 };
		playersVector.clear();

		playersNumber = ReadMemoryFromOffset<int>(PID, baseAddr, playersNumberOffsets, 8);
		//std::cout << playersNumber << std::endl;

		for (int i = 0; i < playersNumber; i++) {
			Player currentPlayer;
			DWORD64 playerPositionOffsets[] = { 0x01B39E08, 0xD0, 0x8, 0xC0, 0x320, 0x2E4, 0x8, 0x10, (DWORD64)(0x20 + i * 8), 0x30, 0x78, 0x114 };
			DWORD64 playerIsDeadOffsets[] = { 0x01B39E08, 0xD0, 0x8, 0xC0, 0x320, 0x2E4, 0x8, 0x10, (DWORD64)(0x20 + i * 8), 0x30, 0x60, 0xC8 };
			DWORD64 playerSteamIDOffsets[] = { 0x01B39E08, 0xD0, 0x8, 0xC0, 0x320, 0x2E4, 0x8, 0x10, (DWORD64)(0x20 + i * 8), 0x20, 0x30 };

			currentPlayer.position = ReadMemoryFromOffset<Vector3>(PID, baseAddr, playerPositionOffsets, 12);
			//std::cout << currentPlayer.position.x << " " << currentPlayer.position.y << " " << currentPlayer.position.z << std::endl;
			currentPlayer.is_dead = ReadMemoryFromOffset<bool>(PID, baseAddr, playerIsDeadOffsets, 12);
			//std::cout << currentPlayer.is_dead << std::endl;
			currentPlayer.steamID = ReadMemoryFromOffset<DWORD64>(PID, baseAddr, playerSteamIDOffsets, 11);
			//std::cout << currentPlayer.steamID << std::endl;

			playersVector.push_back(currentPlayer);
		}
	}
};

namespace ESPRender {
	DWORD PID;
	DWORD64 moduleBaseAddr;
	HWND handleWindow = nullptr;
	std::vector<Player> playersVector;
	std::thread overlayThread;
	std::thread trackerThread;
	bool isRenderRunning = false;
	float screenWidth = 800, screenHeight = 600;
	float fov = 121.0f;
	int playersNumber;
	bool enableESP = true;
	std::array<char, 17> myPlayerSteamID{};
	int myPlayerNumber;

	bool Init(HINSTANCE hInstance, DWORD _PID, DWORD64 _moduleBaseAddr);
	LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam);
	void FollowGame(HWND overlay);
	void BuildWindow(HINSTANCE hInstance);
	Matrix4 ReadViewMatrix();
	Vector3 WorldToScreen(Vector3 myPlayerPosition, Vector3 playerTargetPosition);
	std::vector<Vector3> PreparePlayersToDisplay();
	void Draw(std::vector<Player> _playersVector, int _playersNumber);
	void FindMyPlayerNumber();

	bool Init(HINSTANCE hInstance, DWORD _PID, DWORD64 _moduleBaseAddr) {
		PID = _PID;
		moduleBaseAddr = _moduleBaseAddr;
		isRenderRunning = true;
		DWORD64 myPlayerSteamIDOffsets[] = { 0x0006D088, 0xA8, 0x70, 0x7C0, 0x8, 0x28, 0x98, 0x48 };

		overlayThread = std::thread(BuildWindow, hInstance);
		overlayThread.detach();

		std::wcout << "[I] Window created" << std::endl;

		myPlayerSteamID = ReadMemoryFromOffset<std::array<char, 17>>(PID, ProcessReader::GetBaseAddr(L"vstdlib_s64.dll"), myPlayerSteamIDOffsets, 8);

		// array to DWORD64
		std::string str_myPlayerSteamID(myPlayerSteamID.data());
		try {
			uint64_t uint64_myPlayerSteamID = std::stoull(str_myPlayerSteamID);
			std::cout << "[D] My Steam ID : " << uint64_myPlayerSteamID << std::endl;
		}
		catch (const std::exception& e) {
			std::cout << "[E] Convert failed, brute value : " << str_myPlayerSteamID << " | Error : " << e.what() << std::endl;
			std::system("pause");  // affiche "Press any key to continue..."
			IS_RUNNING = false; // stop App
			return 0;
		}

		return 1;
	}

	void DeInit() {
		isRenderRunning = false;

		if (handleWindow) {
			PostMessage(handleWindow, WM_CLOSE, 0, 0);
		}
		if (overlayThread.joinable()) {
			overlayThread.join();
		}
		if (trackerThread.joinable()) {
			trackerThread.join();
		}

		if (isRenderRunning) std::wcout << "[I] Window deleted" << std::endl;
	}

	LRESULT CALLBACK WindowProc(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
		switch (uMsg) {
		case WM_ERASEBKGND:
			return 1; // Empêche Windows d'effacer le fond (pas de flicker)
		case WM_PAINT: {
			PAINTSTRUCT ps;
			HDC hdc = BeginPaint(hwnd, &ps);

			// Définir la couleur de fond transparent
			HBRUSH hBrush = CreateSolidBrush(RGB(0, 120, 215));
			FillRect(hdc, &ps.rcPaint, hBrush);
			DeleteObject(hBrush);

			if (playersNumber > 1 && enableESP) {
				// Pinceau transparent
				HBRUSH hBrushTransparent = (HBRUSH)GetStockObject(NULL_BRUSH);
				HBRUSH hOldBrush = (HBRUSH)SelectObject(hdc, hBrushTransparent);

				// Créer un stylo rouge pour le contour
				HPEN hPen = CreatePen(PS_SOLID, 2, RGB(255, 0, 0));
				HPEN hOldPen = (HPEN)SelectObject(hdc, hPen);

				float baseHeight = 600.0f;
				float baseWidth = 500.0f;

				std::vector<Vector3> playersCoordsVector = PreparePlayersToDisplay();

				for (Vector3 playerPosOnScreen : playersCoordsVector) {
					if (playerPosOnScreen.z > 0) {
						//std::cout << "screenX : " << playerPosOnScreen.x << "screenY : " << playerPosOnScreen.y << std::endl;
						float distance = playerPosOnScreen.z;

						if (distance < 1.0f) distance = 1.0f;// éviter division par 0

						// On inverse la distance pour grossir quand proche
						float height = baseHeight / distance;
						float width = baseWidth / distance;

						// Calcul des coins
						int left = (int)(playerPosOnScreen.x - width / 2.0f);
						int top = (int)(playerPosOnScreen.y - height / 2.0f);
						int right = (int)(playerPosOnScreen.x + width / 2.0f);
						int bottom = (int)(playerPosOnScreen.y + height / 2.0f);

						if (playerPosOnScreen.x >= -width && playerPosOnScreen.y >= -height && playerPosOnScreen.x <= (screenWidth + width) && playerPosOnScreen.y <= (screenHeight + height)) {
							// Dessiner le rectangle
							Rectangle(hdc, left, top, right, bottom);
						}
						// Dessiner le trait (centre bas écran -> bas milieu du rectangle)
						MoveToEx(hdc, (int)(screenWidth / 2), (int)screenHeight, NULL);
						LineTo(hdc, (left + right) / 2, bottom);
					}
				}
				// Restaurer
				SelectObject(hdc, hOldPen);
				SelectObject(hdc, hOldBrush);
				DeleteObject(hPen);
			}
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

	// Fonction pour suivre la position du jeu
	void FollowGame(HWND overlay) {
		HWND game = nullptr;

		while (isRenderRunning) {
			game = FindWindow(NULL, GAME_NAME);
			if (game) {
				RECT clientRect;
				GetClientRect(game, &clientRect);

				POINT pt = { 0, 0 };
				ClientToScreen(game, &pt);

				int width = clientRect.right - clientRect.left;
				int height = clientRect.bottom - clientRect.top;

				SetWindowPos(overlay, HWND_TOPMOST,
					pt.x, pt.y,
					width, height,
					SWP_NOACTIVATE | SWP_SHOWWINDOW);
			}
			std::this_thread::sleep_for(std::chrono::milliseconds(REFRESH_RATE));
		}
	}

	void BuildWindow(HINSTANCE hInstance) {
		const wchar_t CLASS_NAME[] = L"TspOvrl";

		WNDCLASS wc = {};
		wc.lpfnWndProc = WindowProc;
		wc.hInstance = hInstance;
		wc.lpszClassName = CLASS_NAME;

		RegisterClass(&wc);

		HWND hwnd = CreateWindowEx(
			WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOPMOST,
			CLASS_NAME, L"OvrlTrsp",
			WS_POPUP,
			100, 100, 300, 300,
			nullptr, nullptr, hInstance, nullptr
		);

		handleWindow = hwnd;

		// Définir la transparence
		SetLayeredWindowAttributes(hwnd, RGB(0, 120, 215), 0, LWA_COLORKEY); //180, LWA_ALPHA for half

		// Lancer le suivi du jeu dans un thread
		trackerThread = std::thread(FollowGame, hwnd);
		trackerThread.detach();

		MSG msg = {};
		while (isRenderRunning && GetMessage(&msg, nullptr, 0, 0)) {
			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}
		DestroyWindow(hwnd);
	}

	Matrix4 ReadViewMatrix() {
		DWORD64 viewMatrixOffsets[] = { 0x01A911A8, 0xE50, 0x40, 0x30, 0x90, 0x18, 0x28, 0x114 };
		Matrix4 viewMatrix;

		viewMatrix = ReadMemoryFromOffset<Matrix4>(PID, moduleBaseAddr, viewMatrixOffsets, 8);
		/*printf("+-------------------------------+\n");
		for (int i = 0; i < 4; i++) {
			printf("|");
			for (int j = 0; j < 4; j++) {
				printf(" %7.2f ", viewMatrix.m[i][j]);  // Affichage aligné
			}
			printf("|\n");
		}
		printf("+-------------------------------+\n");*/

		return viewMatrix;
	}

	Vector3 WorldToScreen(Vector3 myPlayerPosition, Vector3 playerTargetPosition) {
		Vector2 fov_values;
		Vector3 playerPosOnScreen;
		Vector3 relativePosition;
		Vector4 clipCoords;
		Vector4 ndc;
		constexpr float PI = 3.14159265358979323846f;

		Matrix4 viewMatrix = ReadViewMatrix();

		playerTargetPosition.y -= 0.75f;
		relativePosition = playerTargetPosition - myPlayerPosition;
		//std::cout << playerTargetPosition.x << " - " << myPlayerPosition.x << " = " << relativePosition.x << std::endl;

		clipCoords.x = viewMatrix.m[0][0] * relativePosition.x + viewMatrix.m[1][0] * relativePosition.y + viewMatrix.m[2][0] * relativePosition.z + viewMatrix.m[3][0];
		clipCoords.y = viewMatrix.m[0][1] * relativePosition.x + viewMatrix.m[1][1] * relativePosition.y + viewMatrix.m[2][1] * relativePosition.z + viewMatrix.m[3][1];
		clipCoords.z = viewMatrix.m[0][2] * relativePosition.x + viewMatrix.m[1][2] * relativePosition.y + viewMatrix.m[2][2] * relativePosition.z + viewMatrix.m[3][2];
		clipCoords.w = viewMatrix.m[0][3] * relativePosition.x + viewMatrix.m[1][3] * relativePosition.y + viewMatrix.m[2][3] * relativePosition.z + viewMatrix.m[3][3];

		//std::cout << "camX : " << clipCoords.x << "camY : " << clipCoords.y << "camZ : " << clipCoords.z << "camW : " << clipCoords.w << std::endl;

		if (clipCoords.z <= 0.1f) {
			return { -1, -1, -1 };
		}
		else {
			//calculates fov because no projection matrix, only view matrix
			fov_values.x = fov * (PI / 180.0f);
			fov_values.y = fov * (PI / 180.0f);

			//calcul NDC
			ndc.x = (clipCoords.x / clipCoords.z) / tan(fov_values.y / 2.0f);
			ndc.y = (clipCoords.y / clipCoords.z) / tan(fov_values.x / 2.0f);
			//std::cout << "ndcX : " << ndc.x << "ndcY : " << ndc.y << std::endl;

			//Calculates the screen coordinates
			playerPosOnScreen.x = (screenWidth / 2.0f) * (1 + ndc.x);
			playerPosOnScreen.y = (screenHeight / 2.0f) * (1 - ndc.y);

			playerPosOnScreen.z = clipCoords.z;

			return playerPosOnScreen;
		}
	}

	std::vector<Vector3> PreparePlayersToDisplay() {
		Vector3 currentPlayerPosOnScreen;
		std::vector<Vector3> playersCoordsVector;

		for (int i = 0; i < playersNumber; i++) {
			if (i != myPlayerNumber && !playersVector[i].is_dead) {
				currentPlayerPosOnScreen = WorldToScreen(playersVector[myPlayerNumber].position, playersVector[i].position);
				playersCoordsVector.push_back(currentPlayerPosOnScreen);
			}
		}

		return playersCoordsVector;
	}

	void Draw(std::vector<Player> _playersVector, int _playersNumber) {
		playersVector = _playersVector;
		playersNumber = _playersNumber;

		FindMyPlayerNumber();

		InvalidateRect(handleWindow, NULL, TRUE); // demande un repaint
		UpdateWindow(handleWindow); // now
	}

	void FindMyPlayerNumber() {
		// array to DWORD64
		std::string str_myPlayerSteamID(myPlayerSteamID.data());
		uint64_t uint64_myPlayerSteamID = std::stoull(str_myPlayerSteamID);

		for (int i = 0; i < playersNumber; i++) {
			if (uint64_myPlayerSteamID == playersVector[i].steamID) {
				myPlayerNumber = i;
				break;
			}
		}
	}
};

namespace MenuRender {
	std::thread menuThread;
	HWND hwndMenu;
	HWND hMessage;
	HWND hEditWidth, hEditHeight;
	HWND hEditFOV;
	HWND hCheckESP;
	int applyID = 1;
	int checkESPID = 2;
	int screenWidthInput = 800; int screenHeightInput = 600;
	float fovInput = 121.0f;
	bool enableESPInput = true;

	void Init(HINSTANCE hInstance);
	LRESULT CALLBACK MenuProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
	void BuildMenu(HINSTANCE hInstance);

	void Init(HINSTANCE hInstance) {
		menuThread = std::thread(BuildMenu, hInstance);
		menuThread.detach();
	}

	LRESULT CALLBACK MenuProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam) {
		static HBRUSH hBackground = CreateSolidBrush(RGB(30, 30, 30));

		switch (msg) {
		case WM_CREATE:
			// Timer qui envoie WM_TIMER toutes les x ms
			SetTimer(hwnd, 1, REFRESH_RATE, NULL);
			return 0;
		case WM_TIMER:
			if (wParam == 1) {
				if (ProcessReader::isStateChanged) {
					if (ProcessReader::isProcessRunning) {
						SetWindowText(hMessage, L"Game is running");
					}
					else {
						SetWindowText(hMessage, L"Game is closed");
					}
				}
			}
			return 0;
		case WM_COMMAND: {
			if (LOWORD(wParam) == applyID) { // Bouton "Apply"
				wchar_t buffer[256];

				// Lire largeur
				GetWindowText(hEditWidth, buffer, 256);
				screenWidthInput = _wtoi(buffer);
				ESPRender::screenWidth = (float)screenWidthInput;

				// Lire hauteur
				GetWindowText(hEditHeight, buffer, 256);
				screenHeightInput = _wtoi(buffer);
				ESPRender::screenHeight = (float)screenHeightInput;

				//fov
				GetWindowText(hEditFOV, buffer, 256);
				fovInput = (float)_wtoi(buffer);
				ESPRender::fov = fovInput;
			}
			if (LOWORD(wParam) == checkESPID) { // checkbox ESP
				// Lire checkbox
				LRESULT state = (SendMessage(hCheckESP, BM_GETCHECK, 0, 0) == BST_CHECKED);
				enableESPInput = (state == BST_CHECKED);
				ESPRender::enableESP = enableESPInput;
			}
			break;
		}
		case WM_CTLCOLORSTATIC: {
			HDC hdcStatic = (HDC)wParam;
			HWND hCtrl = (HWND)lParam;

			if (hCtrl == hMessage) {
				if (ProcessReader::isProcessRunning) {
					SetTextColor(hdcStatic, RGB(0, 255, 0)); // vert
				}
				else {
					SetTextColor(hdcStatic, RGB(255, 0, 0)); // rouge
				}
				SetBkMode(hdcStatic, TRANSPARENT);
				return (INT_PTR)GetSysColorBrush(COLOR_WINDOW);
			}
			break;
		}
		case WM_CLOSE:
			DestroyWindow(hwnd);
			return 0;	
		case WM_DESTROY:
			KillTimer(hwnd, 1);
			PostQuitMessage(0);
			IS_RUNNING = false;
			return 0;
		}
		return DefWindowProc(hwnd, msg, wParam, lParam);
	}

	void BuildMenu(HINSTANCE hInstance) {
		const wchar_t CLASS_NAME[] = L"MenuConfigWindow";
		std::wstring windowTitle = std::wstring(PROGRAM_NAME) + L" Menu";
		std::wstring menuTitle = std::wstring(PROGRAM_NAME) + L" Configuration Menu";
		wchar_t bufferScreenWidth[16];
		swprintf(bufferScreenWidth, 16, L"%d", screenWidthInput);
		wchar_t bufferScreenHeight[16];
		swprintf(bufferScreenHeight, 16, L"%d", screenHeightInput);
		wchar_t bufferFOV[16];
		swprintf(bufferFOV, 16, L"%d", (int)fovInput);
		int windowWidth = 350;
		int windowHeight = 260;

		WNDCLASS wc = {};
		wc.lpfnWndProc = MenuProc;
		wc.hInstance = hInstance;
		wc.lpszClassName = CLASS_NAME;

		RegisterClass(&wc);

		hwndMenu = CreateWindowEx(
			0, CLASS_NAME, windowTitle.c_str(),
			WS_OVERLAPPEDWINDOW & ~(WS_MAXIMIZEBOX | WS_SIZEBOX),
			CW_USEDEFAULT, CW_USEDEFAULT, windowWidth, windowHeight,
			nullptr, nullptr, hInstance, nullptr
		);

		// ===== TITRE =====
		CreateWindow(L"STATIC", menuTitle.c_str(), WS_VISIBLE | WS_CHILD | SS_CENTER,
			10, 10, windowWidth-20, 20, hwndMenu, NULL, hInstance, NULL);

		// ===== MESSAGE DYNAMIQUE =====
		hMessage = CreateWindow(L"STATIC", L"Starting...", WS_VISIBLE | WS_CHILD | SS_CENTER,
			10, 50, windowWidth-20, 20, hwndMenu, NULL, hInstance, NULL);

		// ===== WIDTH & HEIGHT (même ligne) =====
		CreateWindow(L"STATIC", L"Width:", WS_VISIBLE | WS_CHILD, 10, 90, 50, 20, hwndMenu, NULL, hInstance, NULL);
		hEditWidth = CreateWindow(L"EDIT", bufferScreenWidth, WS_VISIBLE | WS_CHILD | WS_BORDER,
			60, 90, 50, 20, hwndMenu, NULL, hInstance, NULL);

		CreateWindow(L"STATIC", L"Height:", WS_VISIBLE | WS_CHILD, 140, 90, 50, 20, hwndMenu, NULL, hInstance, NULL);
		hEditHeight = CreateWindow(L"EDIT", bufferScreenHeight, WS_VISIBLE | WS_CHILD | WS_BORDER,
			200, 90, 50, 20, hwndMenu, NULL, hInstance, NULL);

		// ===== FOV SLIDER =====
		CreateWindow(L"STATIC", L"FOV:", WS_VISIBLE | WS_CHILD, 10, 120, 50, 20, hwndMenu, NULL, hInstance, NULL);
		hEditFOV = CreateWindow(L"EDIT", bufferFOV, WS_CHILD | WS_VISIBLE | WS_BORDER,
			60, 120, 50, 20, hwndMenu, NULL, hInstance, NULL);

		// ===== APPLY BUTTON =====
		CreateWindow(L"BUTTON", L"Apply", WS_VISIBLE | WS_CHILD | BS_DEFPUSHBUTTON,
			windowHeight/2, 150, 80, 20, hwndMenu, (HMENU)(ULONG_PTR)applyID, hInstance, NULL);

		// ===== CHECKBOX =====
		hCheckESP = CreateWindow(L"BUTTON", L"Enable ESP", WS_VISIBLE | WS_CHILD | BS_AUTOCHECKBOX,
			10, 190, 150, 20, hwndMenu, (HMENU)(ULONG_PTR)checkESPID, hInstance, NULL);
		SendMessage(hCheckESP, BM_SETCHECK, enableESPInput ? BST_CHECKED : BST_UNCHECKED, 0);

		ShowWindow(hwndMenu, SW_SHOW);

		// Boucle de messages
		MSG msg;
		while (GetMessage(&msg, nullptr, 0, 0)) {
			TranslateMessage(&msg);
			DispatchMessage(&msg);
		}
	}

	void DeInit() {
		menuThread.join();
	}
}

INT APIENTRY WinMain(HINSTANCE hInstance, HINSTANCE, PSTR cmd_line, INT cmd_show) {
	// Rendre le process DPI aware pour que les coordonnées soient correctes
	SetProcessDpiAwareness(PROCESS_PER_MONITOR_DPI_AWARE);

	if (strstr(cmd_line, "/console")) {
		CreateConsole();
	}
	std::cout << "[I] Pogram started" << std::endl;

	ProcessReader::Init(GAME_PROCESS);
	MenuRender::Init(hInstance);
	Sleep(500); //wait initialization
	
	while (IS_RUNNING) {
		//std::cout << "process running : " << ProcessReader::isProcessRunning << std::endl;
		//std::cout << "process state changed : " << ProcessReader::isStateChanged << std::endl;
		//std::cout << "Width : " << ESPRender::screenWidth << "Heigth : " << ESPRender::screenHeight << "FOV : " << ESPRender::fov << "ESP : " << ESPRender::enableESP << std::endl;

		if (ProcessReader::isProcessRunning) {
			if (ProcessReader::isStateChanged) {
				std::cout << "[I] Game launched" << std::endl;
				std::wcout << "[D] Process ID for " << ProcessReader::processName << " : "; std::cout << ProcessReader::PID << std::endl;
				std::cout << "[I] Waiting for the game load ..." << std::endl;
				Sleep(60000); //wait initialization
				PlayersUpdater::Init(ProcessReader::PID, ProcessReader::GetBaseAddr(L"UnityPlayer.dll"));
				if (ESPRender::Init(hInstance, ProcessReader::PID, ProcessReader::GetBaseAddr(L"UnityPlayer.dll"))) std::cout << "[I] Game loaded" << std::endl;
			}
			PlayersUpdater::Update();
			ESPRender::Draw(PlayersUpdater::playersVector, PlayersUpdater::playersNumber);
		}
		if (ProcessReader::isStateChanged and !ProcessReader::isProcessRunning) {
			std::cout << "[I] Game closed" << std::endl;
			ESPRender::DeInit();
		}
		ProcessReader::Refresh();
		Sleep(REFRESH_RATE);
		//std::wcout << L"SteamID: " << ESPRender::myPlayerSteamID.data() << std::endl;
	}
	ESPRender::DeInit();
	MenuRender::DeInit();

	return 0;
}