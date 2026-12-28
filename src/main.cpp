#include "main.hpp"

#include "GlobalNamespace/LevelCompletionResults.hpp"
#include "GlobalNamespace/LevelCompletionResultsBase.hpp"
#include "GlobalNamespace/PauseController.hpp"
#include "GlobalNamespace/PauseMenuManager.hpp"
#include "GlobalNamespace/PrepareLevelCompletionResults.hpp"
#include "GlobalNamespace/StandardLevelFailedController.hpp"
#include "GlobalNamespace/StandardLevelGameplayManager.hpp"
#include "GlobalNamespace/StandardLevelScenesTransitionSetupData.hpp"
#include "System/Collections/IEnumerator.hpp"
#include "UnityEngine/InputSystem/InputAction.hpp"
#include "UnityEngine/InputSystem/InputActionType.hpp"
#include "UnityEngine/Time.hpp"
#include "UnityEngine/XR/InputDevice.hpp"
#include "UnityEngine/XR/InputDevices.hpp"
#include "UnityEngine/XR/XRNode.hpp"
#include "beatsaber-hook/shared/hooking.hpp"
#include "bsml/shared/BSML.hpp"
#include "bsml/shared/BSML-Lite.hpp"
#include "config.hpp"
#include "beatsaber-hook/shared/safeptr.hpp"
#include "scotland2/shared/modloader.h"

constexpr float hapticAmplitude = 0.8f;
constexpr float hapticDurationSeconds = 0.15f;

static modloader::ModInfo modInfo{MOD_ID, VERSION, 0};

static safe_ptr<UnityEngine::InputSystem::InputAction*> holdButtonAction;
// The option holdButtonAction was created for, to know when the setting changed
static HoldButtonOption const* holdButtonActionOption = nullptr;
static bool isPauseMenuActive = false;
// Pressing pause in the menu resumes like vanilla, but holding it through the resume animation still restarts
static bool isResuming = false;
// Modes without a restart button (multiplayer, etc.) shouldn't allow it either
static bool canPauseRestart = false;
// Set once the button has been let go during a level, so still holding it after a restart
// or from the menus doesn't restart right away
static bool isGameplayHoldArmed = false;
static float heldSeconds = 0;
// Set while the solo fail animation plays, cleared once the level finishes or restarts
static safe_ptr<GlobalNamespace::StandardLevelFailedController*> activeFailedController;

// The Input System isn't ready at late_load, so create the action the first time it's needed,
// and recreate it if the button was changed in the settings since then
static void CreateHoldButtonActionIfNeeded() {
  auto const& option = GetHoldButtonOption();
  if (holdButtonAction && holdButtonActionOption == &option) {
    return;
  }

  if (holdButtonAction) {
    holdButtonAction->Disable();
    holdButtonAction->Dispose();
  }
  holdButtonAction = UnityEngine::InputSystem::InputAction::New_ctor(
    "QuickRestartHold", UnityEngine::InputSystem::InputActionType::Button, option.bindingPath, nullptr, nullptr, nullptr
  );
  // Buttons ignore a press that started before Enable, so holding pause into the first pause menu wouldn't count
  holdButtonAction->wantsInitialStateCheck = true;
  holdButtonAction->Enable();
  holdButtonActionOption = &option;
}

// Returns true once the button has been held long enough, sends the haptic pulse, and resets the hold state
static bool UpdateHoldReachedRestart() {
  if (!holdButtonAction || !holdButtonActionOption || !holdButtonAction->IsPressed()) {
    heldSeconds = 0;
    return false;
  }

  // Unscaled because the game may freeze time while paused
  heldSeconds += UnityEngine::Time::get_unscaledDeltaTime();
  if (heldSeconds < getConfig().HoldDurationSeconds.GetValue()) {
    return false;
  }

  heldSeconds = 0;
  isGameplayHoldArmed = false;

  UnityEngine::XR::InputDevices::GetDeviceAtXRNode(holdButtonActionOption->hand)
    .SendHapticImpulse(0, hapticAmplitude, hapticDurationSeconds);
  return true;
}

static bool CanGameplayRestart(GlobalNamespace::StandardLevelGameplayManager* self) {
  return self->_pauseController && self->_pauseController->_pauseMenuManager && self->_pauseController->_pauseMenuManager->_initData &&
         self->_pauseController->_pauseMenuManager->_initData->showRestartButton;
}

MAKE_HOOK_MATCH(PauseMenuManager_ShowMenu, &GlobalNamespace::PauseMenuManager::ShowMenu, void, GlobalNamespace::PauseMenuManager* self) {
  PauseMenuManager_ShowMenu(self);
  CreateHoldButtonActionIfNeeded();
  isPauseMenuActive = true;
  isResuming = false;
  canPauseRestart = self->_initData && self->_initData->showRestartButton;
  heldSeconds = 0;
}

MAKE_HOOK_MATCH(
  PauseMenuManager_StartResumeAnimation, &GlobalNamespace::PauseMenuManager::StartResumeAnimation, void, GlobalNamespace::PauseMenuManager* self
) {
  PauseMenuManager_StartResumeAnimation(self);
  isResuming = true;
}

MAKE_HOOK_MATCH(
  PauseMenuManager_HandleResumeFromPauseAnimationDidFinish,
  &GlobalNamespace::PauseMenuManager::HandleResumeFromPauseAnimationDidFinish,
  void,
  GlobalNamespace::PauseMenuManager* self
) {
  PauseMenuManager_HandleResumeFromPauseAnimationDidFinish(self);
  isPauseMenuActive = false;
  isResuming = false;
  heldSeconds = 0;
  // Require letting go before a gameplay hold starts, in case the button was held while resuming
  isGameplayHoldArmed = false;
}

MAKE_HOOK_MATCH(
  PauseController_HandlePauseMenuManagerDidPressMenuButton,
  &GlobalNamespace::PauseController::HandlePauseMenuManagerDidPressMenuButton,
  void,
  GlobalNamespace::PauseController* self
) {
  isPauseMenuActive = false;
  isResuming = false;
  heldSeconds = 0;
  PauseController_HandlePauseMenuManagerDidPressMenuButton(self);
}

MAKE_HOOK_MATCH(
  PauseController_HandlePauseMenuManagerDidPressRestartButton,
  &GlobalNamespace::PauseController::HandlePauseMenuManagerDidPressRestartButton,
  void,
  GlobalNamespace::PauseController* self
) {
  isPauseMenuActive = false;
  isResuming = false;
  heldSeconds = 0;
  PauseController_HandlePauseMenuManagerDidPressRestartButton(self);
}

MAKE_HOOK_MATCH(PauseMenuManager_Update, &GlobalNamespace::PauseMenuManager::Update, void, GlobalNamespace::PauseMenuManager* self) {
  PauseMenuManager_Update(self);

  // The menu stops updating once resuming starts, so the resume part is counted in StandardLevelGameplayManager_Update
  if (!isPauseMenuActive || isResuming || !canPauseRestart || !UpdateHoldReachedRestart()) {
    return;
  }

  logger.info("Hold restart triggered in pause menu");
  isPauseMenuActive = false;
  self->RestartButtonPressed();
}

// Only the solo controller, campaign and multiplayer have their own fail controllers
MAKE_HOOK_MATCH(
  StandardLevelFailedController_HandleLevelFailed,
  &GlobalNamespace::StandardLevelFailedController::HandleLevelFailed,
  void,
  GlobalNamespace::StandardLevelFailedController* self
) {
  StandardLevelFailedController_HandleLevelFailed(self);
  CreateHoldButtonActionIfNeeded();
  activeFailedController = self;
  heldSeconds = 0;
}

MAKE_HOOK_MATCH(
  StandardLevelScenesTransitionSetupData_Finish,
  &GlobalNamespace::StandardLevelScenesTransitionSetupData::Finish,
  void,
  GlobalNamespace::StandardLevelScenesTransitionSetupData* self,
  GlobalNamespace::LevelCompletionResults* levelCompletionResults
) {
  // Clear before the fade-out so holding during a natural fail finish can't call Finish a second time
  activeFailedController.clear();
  StandardLevelScenesTransitionSetupData_Finish(self, levelCompletionResults);
}

MAKE_HOOK_MATCH(
  StandardLevelGameplayManager_Start,
  &GlobalNamespace::StandardLevelGameplayManager::Start,
  System::Collections::IEnumerator*,
  GlobalNamespace::StandardLevelGameplayManager* self
) {
  CreateHoldButtonActionIfNeeded();
  // Quitting from the pause menu or failing leaves these set from the last level
  isPauseMenuActive = false;
  isResuming = false;
  isGameplayHoldArmed = false;
  activeFailedController.clear();
  heldSeconds = 0;
  return StandardLevelGameplayManager_Start(self);
}

static void UpdateGameplayHold(GlobalNamespace::StandardLevelGameplayManager* self) {
  // The menu button already pauses the game, and the pause menu counts the hold from there
  if (!holdButtonAction || holdButtonActionOption == &menuButtonOption || !CanGameplayRestart(self)) {
    return;
  }

  if (!isGameplayHoldArmed) {
    isGameplayHoldArmed = !holdButtonAction->IsPressed();
    return;
  }

  if (!UpdateHoldReachedRestart()) {
    return;
  }

  logger.info("Hold restart triggered during gameplay");
  self->_pauseController->Restart();
}

// The pause menu and fail controller stop updating during their animations, so count the hold here
MAKE_HOOK_MATCH(
  StandardLevelGameplayManager_Update, &GlobalNamespace::StandardLevelGameplayManager::Update, void, GlobalNamespace::StandardLevelGameplayManager* self
) {
  StandardLevelGameplayManager_Update(self);

  if (isResuming) {
    if (!canPauseRestart || !UpdateHoldReachedRestart()) {
      return;
    }
    logger.info("Hold restart triggered during resume animation");
    isPauseMenuActive = false;
    isResuming = false;
    if (self->_pauseController) {
      self->_pauseController->Restart();
    }
    return;
  }

  if (!isPauseMenuActive && self->_gameState == GlobalNamespace::StandardLevelGameplayManager_GameState::Playing) {
    UpdateGameplayHold(self);
    return;
  }

  if (!activeFailedController || self->_gameState != GlobalNamespace::StandardLevelGameplayManager_GameState::Failed ||
      !UpdateHoldReachedRestart()) {
    return;
  }

  logger.info("Hold restart triggered during fail animation");
  auto* const failedController = activeFailedController.ptr();
  activeFailedController.clear();
  if (!failedController->_prepareLevelCompletionResults || !failedController->_standardLevelSceneSetupData) {
    return;
  }

  // Stop the fail coroutine so it doesn't also finish the level into the results screen,
  // then finish it as a failed attempt that restarts, like the game's auto restart setting
  failedController->StopAllCoroutines();
  auto* const results = failedController->_prepareLevelCompletionResults->FillLevelCompletionResults(
    GlobalNamespace::LevelCompletionResultsBase_LevelEndStateType::Failed, GlobalNamespace::LevelCompletionResultsBase_LevelEndAction::Restart
  );
  failedController->_standardLevelSceneSetupData->Finish(results);
}

static void SettingsDidActivate(HMUI::ViewController* self, bool firstActivation, bool addedToHierarchy, bool screenSystemEnabling) {
  if (!firstActivation) {
    return;
  }

  // BSML's dropdown takes a mutable span of labels
  static auto holdButtonLabels = [] {
    std::array<std::string_view, holdButtonOptions.size()> labels;
    for (size_t index = 0; index < holdButtonOptions.size(); index++) {
      labels[index] = holdButtonOptions[index].label;
    }
    return labels;
  }();

  auto* const container = BSML::Lite::CreateScrollableSettingsContainer(self->get_transform());
  BSML::Lite::CreateDropdown(container->get_transform(), "Hold Button", GetHoldButtonOption().label, holdButtonLabels, [](StringW value) {
    getConfig().HoldButton.SetValue(static_cast<std::string>(value));
  });
  BSML::Lite::CreateSliderSetting(
    container->get_transform(),
    "Hold Time (seconds)",
    holdDurationStepSeconds,
    getConfig().HoldDurationSeconds.GetValue(),
    minHoldDurationSeconds,
    maxHoldDurationSeconds,
    [](float value) { getConfig().HoldDurationSeconds.SetValue(value); }
  );
}

extern "C" __attribute__((visibility("default"))) void setup(CModInfo* info) noexcept {
  *info = modInfo.to_c();
  getConfig().Init(modInfo);
  logger.info("Completed setup!");
}

extern "C" __attribute__((visibility("default"))) void late_load() noexcept {
  i2c::functions::initialize();
  BSML::Init();
  BSML::Register::RegisterMainMenu("Quick Restart", "Quick Restart", "Configure the quick restart button", SettingsDidActivate);
  INSTALL_HOOK(logger, PauseMenuManager_ShowMenu);
  INSTALL_HOOK(logger, PauseMenuManager_StartResumeAnimation);
  INSTALL_HOOK(logger, PauseMenuManager_HandleResumeFromPauseAnimationDidFinish);
  INSTALL_HOOK(logger, PauseMenuManager_Update);
  INSTALL_HOOK(logger, PauseController_HandlePauseMenuManagerDidPressMenuButton);
  INSTALL_HOOK(logger, PauseController_HandlePauseMenuManagerDidPressRestartButton);
  INSTALL_HOOK(logger, StandardLevelFailedController_HandleLevelFailed);
  INSTALL_HOOK(logger, StandardLevelScenesTransitionSetupData_Finish);
  INSTALL_HOOK(logger, StandardLevelGameplayManager_Start);
  INSTALL_HOOK(logger, StandardLevelGameplayManager_Update);
  logger.info("Completed load!");
}
