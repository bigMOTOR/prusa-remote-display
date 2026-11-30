// SPDX-FileCopyrightText: 2026 Mykola Fiantsev
// SPDX-License-Identifier: GPL-3.0-only

#include <cstdint>
#include <optional>
#include <vector>

#include <gtest/gtest.h>

#include "app_model/display_policy.hpp"
#include "app_store/store.hpp"
#include "display_settings_flow.hpp"
#include "ota/first_boot.hpp"
#include "support/fake_key_value.hpp"
#include "support/state_builders.hpp"

namespace {
using namespace std::chrono_literals;
using namespace prd::app_model;
using namespace prd::app_core;
using namespace prd::provisioning;

class BootImagePort final : public prd::ota::BootPort {
  public:
    prd::ota::BootImage running_image() override {
        return image;
    }
    bool confirm_running_image() override {
        return true;
    }
    prd::ota::BootImage image{prd::ota::BootImage::Ordinary};
};

struct Frame {
    Presentation view;
    std::uint32_t revision{0};
};

struct FlowPort {
    FlowPort() {
        (void)model.add_observer(
            [](const AppState& state, void* context) {
                auto& port = *static_cast<FlowPort*>(context);
                if (!port.flow.hides_live(state)) {
                    port.present(project(state), state.revision);
                }
            },
            this);
    }

    void boot(const ConfigurationStatus config,
              const prd::ota::BootImage image = prd::ota::BootImage::Ordinary,
              const bool has_printer = true) {
        boot_port.image = image;
        health.begin(boot_port);
        ConfigurationObservation saved;
        saved.status = config;
        saved.has_printer_configuration = config == ConfigurationStatus::Valid && has_printer;
        dispatch(Event::configuration_observed(1ms, saved));
        if (saved.has_printer_configuration) {
            NetworkObservation network;
            network.phase = NetworkPhase::Connected;
            dispatch(Event::network_observed(1ms, network));
        }
        flow.begin(*this, 2ms);
        dispatch(Event::provisioning_phase(3ms, ProvisioningPhase::SetupActive));
        dispatch(Event::boot_phase(4ms, BootPhase::Ready));
        open = true;
        if (health.pending()) {
            OtaObservation ota;
            ota.phase = OtaPhase::Validating;
            ota.pending_validation = true;
            dispatch(Event::ota_observed(5ms, ota));
        }
        tick(6ms);
    }

    void tick(const std::chrono::milliseconds now) {
        flow.tick(*this, now, static_cast<std::uint32_t>(now.count()));
        if (model.state().demo_return == DemoReturnPhase::Waiting) {
            model.age_observation_if_due(now);
        }
    }

    void start_demo() {
        queued = DisplayRequest{DisplayAction::Demo, {}};
        tick(10ms);
    }

    void gesture(const ButtonGesture kind) {
        const auto event = Event::button_gesture(20ms, kind);
        if (!flow.consume_gesture(*this, event)) {
            dispatch(event); // Same ordinary reducer entry as app_core.
            ++ordinary_gestures;
        }
    }

    [[nodiscard]] DisplaySettingsConditions conditions() const {
        auto facts = overrides;
        facts.setup_open = open;
        facts.exclusive.first_boot_pending = health.pending();
        facts.exclusive.factory_resetting = model.state().factory_resetting;
        facts.exclusive.factory_reset_confirmation_armed =
            model.state().modal_surface == ModalSurface::FactoryResetConfirmation;
        return facts;
    }

    [[nodiscard]] const AppState& state() const {
        return model.state();
    }
    [[nodiscard]] prd::storage::KeyValue& storage() {
        return bytes;
    }
    [[nodiscard]] bool setup_open() const {
        return open;
    }
    [[nodiscard]] bool receive(DisplayRequest& request) {
        if (!queued.has_value()) {
            return false;
        }
        request = *queued;
        queued.reset();
        return true;
    }
    void dispatch(const Event& event) {
        (void)model.dispatch(event);
    }
    void publish(const DisplaySettings& status) {
        publications.push_back(status);
    }
    void present(const Presentation& view, const std::uint32_t revision) {
        frames.push_back({view, revision});
    }
    void note_activity(std::uint32_t) {
        ++activity;
    }
    void teardown_setup() {
        open = false;
        ++teardowns;
    }

    DisplaySettingsFlow flow;
    prd::app_store::Store model;
    prd::test::FakeKeyValue bytes;
    BootImagePort boot_port;
    prd::ota::FirstBoot health;
    DisplaySettingsConditions overrides;
    std::optional<DisplayRequest> queued;
    std::vector<Frame> frames;
    std::vector<DisplaySettings> publications;
    int activity{0};
    int teardowns{0};
    int ordinary_gestures{0};
    bool open{false};
};

TEST(DisplaySettingsFlowTests, OrdinaryFirstBootLoadsSettingsAndReturnsToSetup) {
    FlowPort port;
    ASSERT_TRUE(prd::config::save_display_preferences(
        port.bytes, {DisplayMode::PrinterStatus, Backlight::Low}));
    port.boot(ConfigurationStatus::Missing);
    ASSERT_FALSE(port.health.pending());
    const auto& first = port.publications.front();
    EXPECT_FALSE(first.adjustable);
    EXPECT_EQ(first.preferences.mode, DisplayMode::PrinterStatus);
    EXPECT_EQ(first.preferences.backlight, Backlight::Low);
    ASSERT_TRUE(port.publications.back().demo_available);

    port.start_demo();
    ASSERT_TRUE(port.publications.back().demo_running);
    EXPECT_EQ(port.frames.back().revision, 0U);
    EXPECT_EQ(port.frames.back().view.subject, SubjectState::Ready);
    port.gesture(ButtonGesture::ShortPress);
    EXPECT_EQ(port.ordinary_gestures, 0);
    EXPECT_EQ(port.frames.back().revision, 0U);
    port.tick(21ms);
    EXPECT_FALSE(port.publications.back().demo_running);
    EXPECT_EQ(port.frames.back().view.provisioning, ProvisioningPhase::SetupActive);
    EXPECT_EQ(port.frames.back().revision, port.model.revision());
    EXPECT_TRUE(port.open);
    EXPECT_EQ(port.teardowns, 0);
    EXPECT_EQ(prd::config::load_display_preferences(port.bytes).backlight, Backlight::Low);
}

TEST(DisplaySettingsFlowTests, ConfiguredExplicitAndTimedExitRestoreTheLiveStoreRevision) {
    for (const bool timed : {false, true}) {
        FlowPort port;
        port.boot(ConfigurationStatus::Valid);
        port.start_demo();
        ASSERT_TRUE(port.publications.back().demo_running);
        const auto exit_at = timed ? 31010ms : 21ms;
        port.dispatch(
            Event::printer_snapshot(timed ? exit_at - 4000ms : 11ms,
                                    prd::test::printer_snapshot(PrinterState::Printing, 1)));
        EXPECT_EQ(port.frames.back().revision, 0U);
        const auto previous_live_revision = port.model.revision();

        if (!timed) {
            port.gesture(ButtonGesture::ShortPress);
            EXPECT_EQ(port.teardowns, 0);
        }
        const auto before_exit = port.frames.size();
        port.tick(exit_at);
        ASSERT_EQ(port.frames.size(), before_exit + 1);
        EXPECT_EQ(port.teardowns, 1);
        EXPECT_FALSE(port.open);
        EXPECT_FALSE(port.publications.back().demo_running);
        EXPECT_EQ(port.model.state().provisioning, ProvisioningPhase::Inactive);
        EXPECT_EQ(port.frames.back().view.subject, SubjectState::Printing);
        EXPECT_FALSE(port.frames.back().view.stale_indicator);
        EXPECT_FALSE(port.frames.back().view.returning_to_printer);
        EXPECT_EQ(port.frames.back().revision, port.model.revision());
        EXPECT_GT(port.frames.back().revision, previous_live_revision);
    }
}

TEST(DisplaySettingsFlowTests, TimedExitDoesNotPresentAStalePrintingReading) {
    FlowPort port;
    port.boot(ConfigurationStatus::Valid);
    port.start_demo();
    port.dispatch(
        Event::printer_snapshot(11ms, prd::test::printer_snapshot(PrinterState::Printing, 1)));
    ASSERT_TRUE(port.frames.back().view.user_demo);

    const auto before_exit = port.frames.size();
    port.tick(31010ms);

    ASSERT_EQ(port.frames.size(), before_exit + 1);
    const auto waiting = port.frames.back().view;
    EXPECT_FALSE(waiting.user_demo);
    EXPECT_FALSE(waiting.stale_indicator);
    EXPECT_FALSE(waiting.progress.known);
    EXPECT_FALSE(waiting.show_operational_form);
    EXPECT_TRUE(waiting.returning_to_printer);
    EXPECT_TRUE(display_policy::holds_awake(port.state()));

    ConnectionObservation version;
    version.phase = ConnectionPhase::Connected;
    port.dispatch(Event::connection_observed(31500ms, version));
    EXPECT_EQ(port.frames.back().view, waiting);

    port.dispatch(
        Event::printer_snapshot(32000ms, prd::test::printer_snapshot(PrinterState::Paused, 2)));
    EXPECT_FALSE(port.frames.back().view.returning_to_printer);
    EXPECT_EQ(port.frames.back().view.subject, SubjectState::Paused);
    EXPECT_EQ(port.frames.back().revision, port.model.revision());
}

TEST(DisplaySettingsFlowTests, AgedBodyUsesTheExistingLossBoundaryAndRetirement) {
    FlowPort port;
    port.boot(ConfigurationStatus::Valid);
    port.start_demo();
    port.dispatch(
        Event::printer_snapshot(11ms, prd::test::printer_snapshot(PrinterState::Printing, 1)));
    port.tick(31010ms);
    ASSERT_TRUE(port.frames.back().view.returning_to_printer);

    ConnectionObservation timeout;
    timeout.phase = ConnectionPhase::PrinterUnavailable;
    port.dispatch(Event::connection_observed(35010ms, timeout));
    EXPECT_TRUE(port.frames.back().view.returning_to_printer);

    port.tick(60011ms);
    EXPECT_TRUE(port.frames.back().view.returning_to_printer);
    const auto waiting_power = display_policy::situation_of(port.state());
    port.tick(60012ms);
    const auto loss = port.frames.back().view;
    EXPECT_FALSE(loss.returning_to_printer);
    EXPECT_TRUE(loss.observation_lost_acknowledgement);
    EXPECT_EQ(loss.observation_lost_origin, LossOriginForm::NoOperationalForm);
    EXPECT_TRUE(loss.demo_return_unavailable);
    EXPECT_FALSE(loss.progress.known);
    EXPECT_FALSE(display_policy::holds_awake(port.state()));
    EXPECT_NE(display_policy::situation_of(port.state()), waiting_power);

    port.dispatch(Event::display_idle_timer_fired(80012ms));
    EXPECT_TRUE(port.frames.back().view.observation_lost);
    EXPECT_FALSE(port.frames.back().view.observation_lost_acknowledgement);
    EXPECT_FALSE(port.frames.back().view.demo_return_unavailable);
    port.tick(100s);
    EXPECT_FALSE(port.frames.back().view.returning_to_printer);
}

TEST(DisplaySettingsFlowTests, StatusFromTheReportAtExpiryWinsBeforeSilenceIsPresented) {
    FlowPort port;
    port.boot(ConfigurationStatus::Valid);
    port.start_demo();
    port.dispatch(
        Event::printer_snapshot(11ms, prd::test::printer_snapshot(PrinterState::Printing, 1)));
    port.tick(31010ms);
    ASSERT_TRUE(port.frames.back().view.returning_to_printer);

    // Production dispatches the transport outcome before the body from this same report.
    ConnectionObservation connected;
    connected.phase = ConnectionPhase::Connected;
    port.dispatch(Event::connection_observed(60012ms, connected));
    EXPECT_TRUE(port.frames.back().view.returning_to_printer);
    EXPECT_FALSE(port.frames.back().view.observation_lost_acknowledgement);
    port.dispatch(
        Event::printer_snapshot(60012ms, prd::test::printer_snapshot(PrinterState::Paused, 2)));
    port.tick(60013ms);
    EXPECT_EQ(port.frames.back().view.subject, SubjectState::Paused);
    EXPECT_FALSE(port.frames.back().view.returning_to_printer);
    EXPECT_FALSE(port.frames.back().view.observation_lost_acknowledgement);
}

TEST(DisplaySettingsFlowTests, AnExpiredPrinterErrorCannotHideUnavailableOnDemoExit) {
    FlowPort port;
    port.boot(ConfigurationStatus::Valid);
    port.dispatch(
        Event::printer_snapshot(7ms, prd::test::printer_snapshot(PrinterState::Error, 1)));
    port.queued = DisplayRequest{DisplayAction::Demo, {}};
    port.tick(61000ms);
    ASSERT_TRUE(port.frames.back().view.user_demo);

    port.tick(92000ms);
    EXPECT_TRUE(port.frames.back().view.observation_lost_acknowledgement);
    EXPECT_FALSE(port.frames.back().view.returning_to_printer);
    EXPECT_FALSE(display_policy::holds_awake(port.state()));
}

TEST(DisplaySettingsFlowTests, FirstPollFailureOrSilentDeadlineEndsReturnWithoutAReading) {
    for (const bool failed_reply : {true, false}) {
        FlowPort port;
        port.boot(ConfigurationStatus::Valid);
        port.start_demo();
        port.gesture(ButtonGesture::ShortPress);
        port.tick(21ms);
        ASSERT_TRUE(port.frames.back().view.returning_to_printer);

        if (failed_reply) {
            ConnectionObservation timeout;
            timeout.phase = ConnectionPhase::PrinterUnavailable;
            port.dispatch(Event::connection_observed(4100ms, timeout));
        } else {
            port.tick(60021ms);
            EXPECT_TRUE(port.frames.back().view.returning_to_printer);
            port.tick(60022ms);
        }

        const auto loss = port.frames.back().view;
        EXPECT_FALSE(loss.returning_to_printer);
        EXPECT_TRUE(loss.observation_lost_acknowledgement);
        EXPECT_TRUE(loss.demo_return_unavailable);
        EXPECT_FALSE(loss.progress.known);
        EXPECT_FALSE(port.state().printer.ever_observed);

        port.dispatch(Event::printer_snapshot(
            61000ms, prd::test::printer_snapshot(PrinterState::Printing, 1)));
        EXPECT_EQ(port.frames.back().view.subject, SubjectState::Printing);
        EXPECT_FALSE(port.frames.back().view.observation_lost);
        EXPECT_FALSE(port.frames.back().view.demo_return_unavailable);

        port.dispatch(Event::confidence_aged(121001ms));
        EXPECT_TRUE(port.frames.back().view.observation_lost);
        EXPECT_TRUE(port.frames.back().view.observation_lost_acknowledgement);
        EXPECT_FALSE(port.frames.back().view.demo_return_unavailable);
        EXPECT_EQ(port.frames.back().view.observation_lost_origin, LossOriginForm::Printing);
    }
}

TEST(DisplaySettingsFlowTests, HigherPrioritySetupPreemptsReturnWithoutReplayingIt) {
    FlowPort port;
    port.boot(ConfigurationStatus::Valid);
    port.start_demo();
    port.gesture(ButtonGesture::ShortPress);
    port.tick(21ms);
    ASSERT_TRUE(port.frames.back().view.returning_to_printer);

    port.dispatch(Event::provisioning_phase(22ms, ProvisioningPhase::SetupActive));
    EXPECT_FALSE(port.frames.back().view.returning_to_printer);
    EXPECT_EQ(port.frames.back().view.provisioning, ProvisioningPhase::SetupActive);
    port.dispatch(Event::provisioning_phase(23ms, ProvisioningPhase::Inactive));
    EXPECT_FALSE(port.frames.back().view.returning_to_printer);
}

TEST(DisplaySettingsFlowTests, AValidStandaloneConfigurationDoesNotWaitForAPrinter) {
    FlowPort port;
    port.boot(ConfigurationStatus::Valid, prd::ota::BootImage::Ordinary, false);
    port.start_demo();
    port.gesture(ButtonGesture::ShortPress);
    port.tick(21ms);
    EXPECT_FALSE(port.open);
    EXPECT_FALSE(port.frames.back().view.user_demo);
    EXPECT_FALSE(port.frames.back().view.returning_to_printer);
    EXPECT_EQ(port.frames.back().view, project(port.state()));
}

TEST(DisplaySettingsFlowTests, ShortAndTimedExitRemoveDemoFromLiveReadyInBothDisplayModes) {
    for (const auto mode : {DisplayMode::Timer, DisplayMode::PrinterStatus}) {
        for (const bool timed : {false, true}) {
            FlowPort port;
            ASSERT_TRUE(prd::config::save_display_preferences(port.bytes, {mode, Backlight::Low}));
            port.boot(ConfigurationStatus::Valid);
            port.start_demo();
            ASSERT_TRUE(port.publications.back().demo_running);
            ASSERT_TRUE(port.frames.back().view.user_demo);
            ASSERT_TRUE(port.frames.back().view.at_visual_rest);
            const auto demo_ready = port.frames.back().view;

            if (timed) {
                port.tick(28010ms);
                ASSERT_TRUE(port.frames.back().view.user_demo);
                EXPECT_EQ(port.frames.back().view.subject, SubjectState::Ready);
            }
            port.dispatch(Event::printer_snapshot(
                timed ? 30s : 11ms, prd::test::printer_snapshot(PrinterState::Ready, 1)));
            if (!timed) {
                EXPECT_EQ(port.frames.back().view, demo_ready);
            }
            if (!timed) {
                port.gesture(ButtonGesture::ShortPress);
                ASSERT_TRUE(port.frames.back().view.user_demo);
            }

            port.tick(timed ? 31010ms : 21ms);
            EXPECT_FALSE(port.publications.back().demo_running);
            const auto& live = port.frames.back();
            EXPECT_EQ(live.view.subject, SubjectState::Ready);
            EXPECT_TRUE(live.view.at_visual_rest);
            EXPECT_FALSE(live.view.user_demo);
            EXPECT_EQ(live.revision, port.model.revision());
            EXPECT_EQ(prd::config::load_display_preferences(port.bytes).mode, mode);
        }
    }
}

TEST(DisplaySettingsFlowTests, PendingSetupSubmissionPreservesSetupOnAnExitTap) {
    FlowPort port;
    port.boot(ConfigurationStatus::Valid);
    port.start_demo();
    port.gesture(ButtonGesture::ShortPress);
    port.overrides.submission_waiting = true;
    port.tick(21ms);
    EXPECT_TRUE(port.open);
    EXPECT_EQ(port.teardowns, 0);
    EXPECT_EQ(port.frames.back().view.provisioning, ProvisioningPhase::SetupActive);
    EXPECT_EQ(port.frames.back().revision, port.model.revision());
}

TEST(DisplaySettingsFlowTests, ValidationOtaAndOrdinaryHoldsDisplaceDemo) {
    FlowPort port;
    port.boot(ConfigurationStatus::Valid);
    port.start_demo();
    port.gesture(ButtonGesture::LongPress);
    EXPECT_EQ(port.ordinary_gestures, 1);
    EXPECT_EQ(port.teardowns, 0);
    EXPECT_EQ(port.frames.back().revision, port.model.revision());

    port.start_demo();
    port.gesture(ButtonGesture::VeryLongPress);
    EXPECT_EQ(port.ordinary_gestures, 2);
    EXPECT_EQ(port.model.state().modal_surface, ModalSurface::FactoryResetConfirmation);
    port.tick(21ms);
    EXPECT_FALSE(port.publications.back().demo_available);
    EXPECT_EQ(port.frames.back().revision, port.model.revision());

    FlowPort validating;
    validating.boot(ConfigurationStatus::Valid);
    validating.start_demo();
    validating.gesture(ButtonGesture::ShortPress);
    validating.overrides.exclusive.configuration_in_flight = true;
    validating.dispatch(
        Event::provisioning_phase(20ms, ProvisioningPhase::ValidatingConfiguration));
    validating.tick(21ms);
    EXPECT_EQ(validating.frames.back().view.provisioning,
              ProvisioningPhase::ValidatingConfiguration);
    EXPECT_EQ(validating.frames.back().revision, validating.model.revision());
    EXPECT_EQ(validating.teardowns, 0);

    FlowPort ota;
    ota.boot(ConfigurationStatus::Valid);
    ota.start_demo();
    ota.gesture(ButtonGesture::ShortPress);
    ota.overrides.exclusive.firmware_update_active = true;
    OtaObservation installing;
    installing.phase = OtaPhase::Installing;
    ota.dispatch(Event::ota_observed(20ms, installing));
    ota.gesture(ButtonGesture::ShortPress);
    EXPECT_EQ(ota.ordinary_gestures, 1);
    ota.tick(21ms);
    EXPECT_EQ(ota.teardowns, 0);
    EXPECT_EQ(ota.frames.back().view.layer, PresentationLayer::ExclusiveOperation);
    EXPECT_EQ(ota.frames.back().revision, ota.model.revision());
    EXPECT_FALSE(ota.publications.back().demo_running);
}

TEST(DisplaySettingsFlowTests, AnAlreadyQueuedSubmissionWinsOverDemoAdmission) {
    FlowPort port;
    port.boot(ConfigurationStatus::Valid);
    port.overrides.submission_waiting = true;
    port.start_demo();
    EXPECT_FALSE(port.publications.back().demo_running);
    EXPECT_EQ(port.activity, 0);
    EXPECT_EQ(port.teardowns, 0);
}

TEST(DisplaySettingsFlowTests, PendingOtaHealthIsDifferentFromOrdinaryFirstBoot) {
    FlowPort port;
    port.boot(ConfigurationStatus::Missing, prd::ota::BootImage::Pending);
    ASSERT_TRUE(port.health.pending());
    EXPECT_FALSE(port.publications.back().demo_available);
    port.start_demo();
    EXPECT_FALSE(port.publications.back().demo_running);
    EXPECT_EQ(port.activity, 0);
    EXPECT_EQ(port.teardowns, 0);
}

} // namespace
