#pragma once

#include <array>
#include <string_view>

#include "UnityEngine/XR/XRNode.hpp"
#include "config-utils/shared/config-utils.hpp"

struct HoldButtonOption {
  std::string_view label;
  // Input System binding path
  std::string_view bindingPath;
  // Hand that gets the haptic pulse
  UnityEngine::XR::XRNode hand;
};

inline constexpr auto leftHand = UnityEngine::XR::XRNode::LeftHand;
inline constexpr auto rightHand = UnityEngine::XR::XRNode::RightHand;

// Triggers and grips are last since they're also used to click UI and grab things
inline constexpr std::array<HoldButtonOption, 13> holdButtonOptions{{
  {"Left Menu", "<XRController>{LeftHand}/{MenuButton}", leftHand},
  {"X", "<XRController>{LeftHand}/{PrimaryButton}", leftHand},
  {"Y", "<XRController>{LeftHand}/{SecondaryButton}", leftHand},
  {"A", "<XRController>{RightHand}/{PrimaryButton}", rightHand},
  {"B", "<XRController>{RightHand}/{SecondaryButton}", rightHand},
  {"Left Stick Click", "<XRController>{LeftHand}/{Primary2DAxisClick}", leftHand},
  {"Right Stick Click", "<XRController>{RightHand}/{Primary2DAxisClick}", rightHand},
  // Binding the stick axis to a button action presses it when pushed far enough in any direction
  {"Left Stick Push", "<XRController>{LeftHand}/{Primary2DAxis}", leftHand},
  {"Right Stick Push", "<XRController>{RightHand}/{Primary2DAxis}", rightHand},
  {"Left Trigger", "<XRController>{LeftHand}/{TriggerButton}", leftHand},
  {"Right Trigger", "<XRController>{RightHand}/{TriggerButton}", rightHand},
  {"Left Grip", "<XRController>{LeftHand}/{GripButton}", leftHand},
  {"Right Grip", "<XRController>{RightHand}/{GripButton}", rightHand},
}};

// The game pauses with this one
inline constexpr HoldButtonOption const& menuButtonOption = holdButtonOptions[0];

inline constexpr float minHoldDurationSeconds = 0.1f;
inline constexpr float maxHoldDurationSeconds = 1.0f;
inline constexpr float holdDurationStepSeconds = 0.05f;

DECLARE_CONFIG(Config) {
  CONFIG_VALUE(HoldButton, std::string, "Hold Button", std::string(holdButtonOptions[0].label));
  CONFIG_VALUE(HoldDurationSeconds, float, "Hold Duration Seconds", 0.25f);
};

// Falls back to the first option if the config has an unknown label
inline HoldButtonOption const& GetHoldButtonOption() {
  std::string const configuredLabel = getConfig().HoldButton.GetValue();
  for (auto const& option : holdButtonOptions) {
    if (option.label == configuredLabel) {
      return option;
    }
  }
  return holdButtonOptions[0];
}
