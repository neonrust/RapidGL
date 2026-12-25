#pragma once

#include <GLFW/glfw3.h>
#include <glm/vec2.hpp>

#include "container_types.h"

namespace RGL
{

enum class KeyCode
{
	None = GLFW_KEY_UNKNOWN,
	Backspace = GLFW_KEY_BACKSPACE,
	Delete = GLFW_KEY_DELETE,
	Tab = GLFW_KEY_TAB,
	Return = GLFW_KEY_ENTER,
	Pause = GLFW_KEY_PAUSE,
	Escape = GLFW_KEY_ESCAPE,
	Space = GLFW_KEY_SPACE,
	Keypad0 = GLFW_KEY_KP_0,
	Keypad1 = GLFW_KEY_KP_1,
	Keypad2 = GLFW_KEY_KP_2,
	Keypad3 = GLFW_KEY_KP_3,
	Keypad4 = GLFW_KEY_KP_4,
	Keypad5 = GLFW_KEY_KP_5,
	Keypad6 = GLFW_KEY_KP_6,
	Keypad7 = GLFW_KEY_KP_7,
	Keypad8 = GLFW_KEY_KP_8,
	Keypad9 = GLFW_KEY_KP_9,
	KeypadPeriod = GLFW_KEY_KP_DECIMAL,
	KeypadDivide = GLFW_KEY_KP_DIVIDE,
	KeypadMultiply = GLFW_KEY_KP_MULTIPLY,
	KeypadMinus = GLFW_KEY_KP_SUBTRACT,
	KeypadPlus = GLFW_KEY_KP_ADD,
	KeypadEnter = GLFW_KEY_KP_ENTER,
	KeypadEquals = GLFW_KEY_KP_EQUAL,
	UpArrow = GLFW_KEY_UP,
	DownArrow = GLFW_KEY_DOWN,
	RightArrow = GLFW_KEY_RIGHT,
	LeftArrow = GLFW_KEY_LEFT,
	Insert = GLFW_KEY_INSERT,
	Home = GLFW_KEY_HOME,
	End = GLFW_KEY_END,
	PageUp = GLFW_KEY_PAGE_UP,
	PageDown = GLFW_KEY_PAGE_DOWN,
	F1 = GLFW_KEY_F1,
	F2 = GLFW_KEY_F2,
	F3 = GLFW_KEY_F3,
	F4 = GLFW_KEY_F4,
	F5 = GLFW_KEY_F5,
	F6 = GLFW_KEY_F6,
	F7 = GLFW_KEY_F7,
	F8 = GLFW_KEY_F8,
	F9 = GLFW_KEY_F9,
	F10 = GLFW_KEY_F10,
	F11 = GLFW_KEY_F11,
	F12 = GLFW_KEY_F12,
	F13 = GLFW_KEY_F13,
	F14 = GLFW_KEY_F14,
	F15 = GLFW_KEY_F15,
	Alpha0 = GLFW_KEY_0,
	Alpha1 = GLFW_KEY_1,
	Alpha2 = GLFW_KEY_2,
	Alpha3 = GLFW_KEY_3,
	Alpha4 = GLFW_KEY_4,
	Alpha5 = GLFW_KEY_5,
	Alpha6 = GLFW_KEY_6,
	Alpha7 = GLFW_KEY_7,
	Alpha8 = GLFW_KEY_8,
	Alpha9 = GLFW_KEY_9,
	Comma = GLFW_KEY_COMMA,
	Minus = GLFW_KEY_MINUS,
	Period = GLFW_KEY_PERIOD,
	Slash = GLFW_KEY_SLASH,
	Semicolon = GLFW_KEY_SEMICOLON,
	Equals = GLFW_KEY_EQUAL,
	LeftBracket = GLFW_KEY_LEFT_BRACKET,
	RightBracket = GLFW_KEY_RIGHT_BRACKET,
	Backslash = GLFW_KEY_BACKSLASH,
	A = GLFW_KEY_A,
	B = GLFW_KEY_B,
	C = GLFW_KEY_C,
	D = GLFW_KEY_D,
	E = GLFW_KEY_E,
	F = GLFW_KEY_F,
	G = GLFW_KEY_G,
	H = GLFW_KEY_H,
	I = GLFW_KEY_I,
	J = GLFW_KEY_J,
	K = GLFW_KEY_K,
	L = GLFW_KEY_L,
	M = GLFW_KEY_M,
	N = GLFW_KEY_N,
	O = GLFW_KEY_O,
	P = GLFW_KEY_P,
	Q = GLFW_KEY_Q,
	R = GLFW_KEY_R,
	S = GLFW_KEY_S,
	T = GLFW_KEY_T,
	U = GLFW_KEY_U,
	V = GLFW_KEY_V,
	W = GLFW_KEY_W,
	X = GLFW_KEY_X,
	Y = GLFW_KEY_Y,
	Z = GLFW_KEY_Z,
	Backtick = GLFW_KEY_GRAVE_ACCENT,
	Numlock = GLFW_KEY_NUM_LOCK,
	CapsLock = GLFW_KEY_CAPS_LOCK,
	ScrollLock = GLFW_KEY_SCROLL_LOCK,
	RightShift = GLFW_KEY_RIGHT_SHIFT,
	LeftShift = GLFW_KEY_LEFT_SHIFT,
	RightControl = GLFW_KEY_RIGHT_CONTROL,
	LeftControl = GLFW_KEY_LEFT_CONTROL,
	RightAlt = GLFW_KEY_RIGHT_ALT,
	LeftAlt = GLFW_KEY_LEFT_ALT,
	PrintScreen = GLFW_KEY_PRINT_SCREEN,
	Menu = GLFW_KEY_MENU,
};

enum MouseButton
{
	Left = GLFW_MOUSE_BUTTON_LEFT,
	Middle = GLFW_MOUSE_BUTTON_MIDDLE,
	Right = GLFW_MOUSE_BUTTON_RIGHT,
	Mouse1 = GLFW_MOUSE_BUTTON_1,  // left
	Mouse2 = GLFW_MOUSE_BUTTON_2,  // right
	Mouse3 = GLFW_MOUSE_BUTTON_3,  // middle
	Mouse4 = GLFW_MOUSE_BUTTON_4,
	Mouse5 = GLFW_MOUSE_BUTTON_5,
	Mouse6 = GLFW_MOUSE_BUTTON_6,
	Mouse7 = GLFW_MOUSE_BUTTON_7,
	Mouse8 = GLFW_MOUSE_BUTTON_8
};

enum class ControllerButton
{
	A = GLFW_GAMEPAD_BUTTON_A,
	B = GLFW_GAMEPAD_BUTTON_B,
	X = GLFW_GAMEPAD_BUTTON_X,
	Y = GLFW_GAMEPAD_BUTTON_Y,

	CROSS = GLFW_GAMEPAD_BUTTON_CROSS,
	CIRCLE = GLFW_GAMEPAD_BUTTON_CIRCLE,
	SQUARE = GLFW_GAMEPAD_BUTTON_SQUARE,
	TRIANGLE = GLFW_GAMEPAD_BUTTON_TRIANGLE,

	LeftBumper = GLFW_GAMEPAD_BUTTON_LEFT_BUMPER,
	RightBumper = GLFW_GAMEPAD_BUTTON_RIGHT_BUMPER,

	LeftThumb = GLFW_GAMEPAD_BUTTON_LEFT_THUMB,
	RightThumb = GLFW_GAMEPAD_BUTTON_RIGHT_THUMB,

	Up = GLFW_GAMEPAD_BUTTON_DPAD_UP,
	Right = GLFW_GAMEPAD_BUTTON_DPAD_RIGHT,
	Down = GLFW_GAMEPAD_BUTTON_DPAD_DOWN,
	Left = GLFW_GAMEPAD_BUTTON_DPAD_LEFT,

	Start = GLFW_GAMEPAD_BUTTON_START,
	Back = GLFW_GAMEPAD_BUTTON_BACK,
	Guide = GLFW_GAMEPAD_BUTTON_GUIDE,
};

enum class MouseAxis2d
{
	Position,
};

enum class MouseAxis1d
{
	Horizontal,
	Vertical,
};

enum class ControllerAxis2d
{
	LeftThumb,   // { LeftThumbH, LeftThumbV }
	RightThumb,  // { RightThumbH, RightThumbV }
};

enum class ControllerAxis1d : int
{
	LeftThumbH   = GLFW_GAMEPAD_AXIS_LEFT_X,
	LeftThumbV   = GLFW_GAMEPAD_AXIS_LEFT_Y,
	RightThumbH  = GLFW_GAMEPAD_AXIS_RIGHT_Y,
	RightThumbV  = GLFW_GAMEPAD_AXIS_RIGHT_Y,

	LeftTrigger  = GLFW_GAMEPAD_AXIS_LEFT_TRIGGER,
	RightTrigger = GLFW_GAMEPAD_AXIS_RIGHT_TRIGGER,
};

class ActionBind;
class AxisBind1d;
class AxisBind2d;

class Input final
{
	friend ActionBind;
	friend AxisBind1d;
	friend AxisBind2d;

public:
	static void init(GLFWwindow * window);
	static void update();

protected:
	Input() = delete;
	~Input() = delete;
	Input(const Input &) = delete;
	Input & operator=(const Input &) = delete;

	static void addBind(ActionBind *bind);
	static void removeBind(ActionBind *bind);

	static bool isKeyDown(KeyCode keyCode);
	static bool wasKeyDown(KeyCode keyCode);
	static bool wasKeyPressed(KeyCode keyCode);    // changed since last frame
	static bool wasKeyReleased(KeyCode keyCode);   // changed since last frame
	static bool keyToggledState(KeyCode keyCode, bool toggleOnPress=true);

	static bool isMouseDown(MouseButton button);
	static bool wasMouseDown(MouseButton button);
	static bool wasMousePressed(MouseButton button);  // changed since last frame
	static bool wasMouseReleased(MouseButton button); // changed since last frame
	static bool mouseToggledState(MouseButton button, bool toggleOnPress=true);

	static glm::uvec2 mouseRange();  // i.e. window size
	static glm::vec2 mousePosition();
	static void setMousePosition(const glm::vec2 &pos);
	static bool enableRawMouseMotion(bool enabled);
	static bool isRawMouseMotionEnabled();
	static void setMouseCursorVisible(bool visible);
	static bool isMouseInfiniteMode();
	static bool setMouseInfiniteMode(bool enable);

	void activateController(int idx);
	static float controllerAxis(int controllerIdx, ControllerAxis1d axis);
	static glm::vec2 controllerAxis(int controllerIdx, ControllerAxis2d axis);
	static bool isControllerButtonDown(int controllerIdx, ControllerButton button);
	static bool wasControllerButtonDown(int controllerIdx, ControllerButton button);
	static bool wasControllerButtonPressed(int controllerIdx, ControllerButton button);
	static bool wasControllerButtonReleased(int controllerIdx, ControllerButton button);
	static bool controllerButtonToggledState(int controllerIdx, ControllerButton button, bool toggleOnPress=true);

	static void addUsage(KeyCode key);
	static void addUsage(MouseButton btn);
	static void addUsage(std::pair<int, ControllerButton> btn);
	static void removeUsage(KeyCode key);
	static void removeUsage(MouseButton btn);
	static void removeUsage(std::pair<int, ControllerButton> btn);
};

} // RGL
