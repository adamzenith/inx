/**
 * @file InputManager.cpp
 * @brief Definitions for InputManager.
 */

#include "InputManager.h"

const int InputManager::ADC_RANGES_1[] = {ADC_NO_BUTTON, 3100, 2090, 750, INT32_MIN};
const int InputManager::ADC_RANGES_2[] = {ADC_NO_BUTTON, 1120, INT32_MIN};
const char* InputManager::BUTTON_NAMES[] = {"Back", "Confirm", "Left", "Right", "Up", "Down", "Power"};

InputManager::InputManager()
    : currentState(0), lastState(0), pressedEvents(0), releasedEvents(0), lastDebounceTime(0) {}

void InputManager::begin() {
  if (!sampleMutex) {
    sampleMutex = xSemaphoreCreateMutex();
  }
  pinMode(BUTTON_ADC_PIN_1, INPUT);
  pinMode(BUTTON_ADC_PIN_2, INPUT);
  pinMode(POWER_BUTTON_PIN, INPUT_PULLUP);
  analogSetAttenuation(ADC_11db);
}

int InputManager::getButtonFromADC(const int adcValue, const int ranges[], const int numButtons) {
  for (int i = 0; i < numButtons; i++) {
    if (ranges[i + 1] < adcValue && adcValue <= ranges[i]) {
      return i;
    }
  }

  return -1;
}

uint8_t InputManager::getState() {
  uint8_t state = 0;

  const int adcValue1 = analogRead(BUTTON_ADC_PIN_1);
  const int button1 = getButtonFromADC(adcValue1, ADC_RANGES_1, NUM_BUTTONS_1);
  if (button1 >= 0) {
    state |= (1 << button1);
  }

  const int adcValue2 = analogRead(BUTTON_ADC_PIN_2);
  const int button2 = getButtonFromADC(adcValue2, ADC_RANGES_2, NUM_BUTTONS_2);
  if (button2 >= 0) {
    state |= (1 << (button2 + 4));
  }

  if (digitalRead(POWER_BUTTON_PIN) == LOW) {
    state |= (1 << BTN_POWER);
  }

  return state;
}

void InputManager::injectOneShotPress(const uint8_t buttonIndex) {
  if (buttonIndex <= BTN_POWER) {
    pendingInjectPress |= static_cast<uint8_t>(1u << buttonIndex);
  }
}

void InputManager::sample(const unsigned long currentTime, uint8_t& outPressed, uint8_t& outReleased) {
  const uint8_t state = getState();

  outPressed = 0;
  outReleased = 0;

  if (state != lastState) {
    lastDebounceTime = currentTime;
    lastState = state;
  }

  if ((currentTime - lastDebounceTime) > DEBOUNCE_DELAY) {
    if (state != currentState) {
      outPressed = state & ~currentState;
      outReleased = currentState & ~state;

      currentState = state;
    }
  }
}

void InputManager::sampleAndQueue() {
  uint8_t pressed = 0;
  uint8_t released = 0;
  const unsigned long now = millis();
  sample(now, pressed, released);
  if (!pressed && !released) return;
  // On saturation preserve the oldest edges and always converge on physical state.
  if (queued < capacity) ++queued;
  edges[(head + queued - 1) % capacity] = {now, currentState};
}

void InputManager::poll() {
  if (sampleMutex && xSemaphoreTake(sampleMutex, 0) != pdTRUE) {
    return;  // update() is sampling right now
  }
  sampleAndQueue();
  if (sampleMutex) {
    xSemaphoreGive(sampleMutex);
  }
}

void InputManager::update() {
  if (sampleMutex) {
    xSemaphoreTake(sampleMutex, portMAX_DELAY);
  }
  sampleAndQueue();
  pressedEvents = releasedEvents = 0;
  if (queued) {
    const auto pop = [this]() {
      const Edge edge = edges[head];
      head = (head + 1) % capacity;
      --queued;
      return edge;
    };
    const Edge edge = pop();
    pressedEvents = edge.state & ~delivered;
    releasedEvents = delivered & ~edge.state;
    if (!delivered && edge.state) deliveredStart = edge.time;
    delivered = edge.state;
    if (!delivered) duration = edge.time - deliveredStart;
    // Deliver a complete isolated gesture in one frame. Do not fold chord transitions.
    if (pressedEvents && !releasedEvents && queued && !edges[head].state && delivered == pressedEvents &&
        !(delivered & (delivered - 1))) {
      duration = pop().time - deliveredStart;
      releasedEvents = delivered;
      delivered = 0;
    }
  }
  if (sampleMutex) {
    xSemaphoreGive(sampleMutex);
  }

  if (pendingInjectPress != 0) {
    pressedEvents |= pendingInjectPress;
    pendingInjectPress = 0;
  }
}

bool InputManager::isPressed(const uint8_t buttonIndex) const { return delivered & (1 << buttonIndex); }

bool InputManager::wasPressed(const uint8_t buttonIndex) const { return pressedEvents & (1 << buttonIndex); }

bool InputManager::wasAnyPressed() const { return pressedEvents > 0; }

bool InputManager::wasReleased(const uint8_t buttonIndex) const { return releasedEvents & (1 << buttonIndex); }

bool InputManager::wasAnyReleased() const { return releasedEvents > 0; }

unsigned long InputManager::getHeldTime() const {
  return delivered ? (queued ? edges[head].time : millis()) - deliveredStart : duration;
}

const char* InputManager::getButtonName(const uint8_t buttonIndex) {
  if (buttonIndex <= BTN_POWER) {
    return BUTTON_NAMES[buttonIndex];
  }
  return "Unknown";
}

bool InputManager::isPowerButtonPressed() const { return isPressed(BTN_POWER); }
