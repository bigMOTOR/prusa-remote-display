// SPDX-FileCopyrightText: 2026 Mykola Fiantsev
// SPDX-License-Identifier: GPL-3.0-only

#include "setup_entry.hpp"

#include <algorithm>
#include <chrono>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include "app_model/presentation.hpp"
#include "app_store/store.hpp"
#include "support/state_builders.hpp"
#include "surface.hpp"

// The order a setup session comes into existence in — Milestone 3.11 finding F-B.
//
// ⛔ WHY THIS FILE EXISTS. F-B was a sequencing defect in our own orchestration: the panel was
// handed a session before the address it derives had been published, so a deliberate re-entry
// showed a network and a password with no address, and the access point's own Origin was briefly
// absent from the allow-list. None of that depends on hardware. It was found by pressing a
// physical button, which is the wrong instrument for a deterministic ordering bug — this file is
// the right one.
//
// ⬅️ THE FAKE ADAPTER USES THE REAL Surfaces AND THE REAL URL DERIVATION. provisioning::Surfaces
// and setup_url_for() both compile on the host, so what is asserted below is the production
// membership rule and the production address string, not a restatement of either. Only the driver
// calls — bringing up a radio, binding a socket, drawing on a panel — are stood in for.

namespace {

using namespace std::chrono_literals;

using prd::app_core::setup_entry::begin;
using prd::app_core::setup_entry::Origin;
using prd::app_core::setup_entry::Outcome;
using prd::app_core::setup_entry::Steps;
using prd::app_model::BootPhase;
using prd::app_model::ConfigurationObservation;
using prd::app_model::ConfigurationStatus;
using prd::app_model::DeviceFaultReason;
using prd::app_model::Event;
using prd::app_model::Presentation;
using prd::app_model::PresentationLayer;
using prd::app_model::project;
using prd::app_model::ProvisioningPhase;
using prd::app_model::SetupReopenReason;
using prd::app_model::Timestamp;
using prd::provisioning::permits_mutation;
using prd::provisioning::setup_url_for;
using prd::provisioning::Surface;
using prd::provisioning::Surfaces;

constexpr std::string_view kAccessPoint = "192.168.4.1";
constexpr std::string_view kStation = "192.168.1.42";
constexpr std::string_view kHostname = "display-0c01.local";

// Stands in for the composition root: the driver state the real adapters own, plus the real
// reachable set they publish into.
struct Bench {
    std::vector<std::string> calls;
    prd::app_store::Store store;
    std::vector<Presentation> displayed;
    Presentation during_start;

    // Whether the radio actually raised the access point.
    bool access_point_up{false};
    bool access_point_start_succeeds{true};

    // Whether a server is listening. True on entry models the case that hid F-B: on a deliberate
    // re-entry the server is ALREADY running from boot, so provisioning::start() returns at its
    // `g_server != nullptr` guard and seeds nothing.
    bool server_already_running{false};
    bool server_start_succeeds{true};

    // The production reachable set, published into by step 2 and read by step 4.
    Surfaces surfaces;

    // What the panel was handed. Empty address is the F-B symptom.
    bool session_submitted{false};
    bool session_discarded{false};
    std::string submitted_address;
};

void publish_editing(void* const context) {
    auto& bench = *static_cast<Bench*>(context);
    bench.calls.emplace_back("publish_editing");
}

bool start_access_point(void* const context) {
    auto& bench = *static_cast<Bench*>(context);
    bench.calls.emplace_back("start_access_point");
    bench.during_start = project(bench.store.state());

    if (!bench.access_point_start_succeeds) {
        return false;
    }

    bench.access_point_up = true;
    return true;
}

// refresh_reachability()'s production behaviour: each slot is present only while genuinely
// active, read from its owner rather than remembered.
void publish_addresses(void* const context) {
    auto& bench = *static_cast<Bench*>(context);
    bench.calls.emplace_back("publish_addresses");

    bench.surfaces.set_access_point(bench.access_point_up ? kAccessPoint : std::string_view{});
    bench.surfaces.set_station(kStation);
    bench.surfaces.set_hostname(kHostname);
}

bool start_server(void* const context) {
    auto& bench = *static_cast<Bench*>(context);
    bench.calls.emplace_back("start_server");

    // The re-entry case, and the reason F-B survived first-time provisioning: an already-running
    // server starts nothing and therefore seeds no address.
    if (bench.server_already_running) {
        return true;
    }

    return bench.server_start_succeeds;
}

// provisioning::url()'s production behaviour, through the production derivation.
void submit_session(void* const context) {
    auto& bench = *static_cast<Bench*>(context);
    bench.calls.emplace_back("submit_session");

    bench.session_submitted = true;
    bench.submitted_address = setup_url_for(bench.surfaces.access_point());
}

void discard_session(void* const context) {
    auto& bench = *static_cast<Bench*>(context);
    bench.calls.emplace_back("discard_session");
    bench.session_discarded = true;
}

void open_privileged_window(void* const context) {
    auto& bench = *static_cast<Bench*>(context);
    bench.calls.emplace_back("open_privileged_window");
}

prd::app_model::Timestamp now() {
    return std::chrono::seconds{1};
}

void dispatch(const Event& event, void* const context) {
    auto& bench = *static_cast<Bench*>(context);
    bench.calls.emplace_back("dispatch");
    (void)bench.store.dispatch(event);
}

void observe_presentation(const prd::app_model::AppState& state, void* const context) {
    auto& bench = *static_cast<Bench*>(context);
    bench.displayed.push_back(project(state));
}

constexpr Steps kSteps{
    &publish_editing, &start_access_point, &publish_addresses,      &start_server,
    &submit_session,  &discard_session,    &open_privileged_window, &now,
    &dispatch};

// The re-entry shape: a provisioned device, joined, with the local server already up from boot.
Bench reentry_bench() {
    Bench bench;
    bench.server_already_running = true;
    auto state = prd::test::booted_device();
    state = prd::test::with_connection(state, prd::app_model::ConnectionPhase::Connected, {});
    state = prd::test::with_printer_state(state, prd::app_model::PrinterState::Ready, {}, 1);
    bench.store = prd::app_store::Store{state};
    return bench;
}

} // namespace

// --- The ordering itself -----------------------------------------------------

TEST(SetupEntryTests, TheAddressIsPublishedBeforeTheSessionIsSubmitted) {
    // ⛔ THE F-B REGRESSION. Publication must precede submission, because the address the panel is
    // given is derived from what publication wrote.
    Bench bench = reentry_bench();

    EXPECT_EQ(begin(kSteps, &bench, Origin::Deliberate), Outcome::Started);

    const auto published = std::find(bench.calls.begin(), bench.calls.end(), "publish_addresses");
    const auto submitted = std::find(bench.calls.begin(), bench.calls.end(), "submit_session");

    ASSERT_NE(published, bench.calls.end());
    ASSERT_NE(submitted, bench.calls.end());
    EXPECT_LT(published, submitted) << "the panel was handed an address before one was published";
}

TEST(SetupEntryTests, TheDeliberateStepsRunInTheOneOrderThatWorks) {
    Bench bench = reentry_bench();

    EXPECT_EQ(begin(kSteps, &bench, Origin::Deliberate), Outcome::Started);
    EXPECT_EQ(bench.calls,
              (std::vector<std::string>{"publish_editing", "start_access_point",
                                        "publish_addresses", "start_server", "submit_session",
                                        "open_privileged_window", "dispatch"}));
    EXPECT_FALSE(bench.session_discarded);
}

// --- What must be true once the access point is up ---------------------------

TEST(SetupEntryTests, TheSetupSurfaceContainsTheAccessPointAddress) {
    Bench bench = reentry_bench();
    ASSERT_EQ(begin(kSteps, &bench, Origin::Deliberate), Outcome::Started);

    EXPECT_EQ(bench.surfaces.access_point(), kAccessPoint);
    EXPECT_TRUE(bench.surfaces.allows_origin("http://192.168.4.1"));
}

TEST(SetupEntryTests, TheDerivedUrlIsTheSetupAddress) {
    Bench bench = reentry_bench();
    ASSERT_EQ(begin(kSteps, &bench, Origin::Deliberate), Outcome::Started);

    const std::string url = setup_url_for(bench.surfaces.access_point());

    EXPECT_FALSE(url.empty());
    EXPECT_EQ(url, "http://192.168.4.1");
}

TEST(SetupEntryTests, TheSessionHandedToThePanelCarriesThatAddress) {
    // The visible half of F-B: this is the row that was missing on the physical panel.
    Bench bench = reentry_bench();
    ASSERT_EQ(begin(kSteps, &bench, Origin::Deliberate), Outcome::Started);

    EXPECT_TRUE(bench.session_submitted);
    EXPECT_FALSE(bench.submitted_address.empty()) << "this is exactly the absent Address row";
    EXPECT_EQ(bench.submitted_address, "http://192.168.4.1");
}

TEST(SetupEntryTests, TheSetupSurfaceIsMutationCapableAtThatPoint) {
    // ⛔ THE HALF THAT WAS NOT VISIBLE ON THE PANEL. Until the address is published the access
    // point classifies as StationLan, so a submission from the setup page — the only caller the
    // privileged surface exists for — is refused. The panel row was the symptom; this was the bug.
    Bench bench = reentry_bench();
    ASSERT_EQ(begin(kSteps, &bench, Origin::Deliberate), Outcome::Started);

    EXPECT_EQ(bench.surfaces.classify(kAccessPoint), Surface::SetupAccessPoint);
    EXPECT_TRUE(permits_mutation(bench.surfaces.classify(kAccessPoint)));

    // And the LAN half is still read-only, so the fix widened nothing.
    EXPECT_EQ(bench.surfaces.classify(kStation), Surface::StationLan);
    EXPECT_FALSE(permits_mutation(bench.surfaces.classify(kStation)));
}

// --- First-time provisioning, the shape that hid the defect ------------------

TEST(SetupEntryTests, FirstTimeProvisioningReachesTheSameStateByTheSamePath) {
    // No server running yet, so provisioning::start() genuinely starts one. This shape worked
    // before the fix, and it must still work after it — by the same route, not a special case.
    Bench bench;
    bench.server_already_running = false;

    EXPECT_EQ(begin(kSteps, &bench, Origin::ColdBoot), Outcome::Started);
    EXPECT_EQ(bench.calls,
              (std::vector<std::string>{"publish_editing", "dispatch", "start_access_point",
                                        "publish_addresses", "start_server", "submit_session",
                                        "open_privileged_window", "dispatch"}));
    EXPECT_EQ(bench.during_start.provisioning, ProvisioningPhase::SetupRequired);
    EXPECT_EQ(bench.submitted_address, "http://192.168.4.1");
}

// --- Failure paths -----------------------------------------------------------

TEST(SetupEntryTests, AnAccessPointThatDidNotStartDiscardsTheSessionAndSubmitsNothing) {
    // The session's password exists nowhere but the panel, so a session that cannot be joined
    // must not be left drawn — and must not outlive the attempt.
    Bench bench = reentry_bench();
    bench.access_point_start_succeeds = false;

    EXPECT_EQ(begin(kSteps, &bench, Origin::Deliberate), Outcome::AccessPointUnavailable);
    EXPECT_EQ(bench.calls, (std::vector<std::string>{"publish_editing", "start_access_point",
                                                     "discard_session", "dispatch"}));
    EXPECT_TRUE(bench.session_discarded);
    EXPECT_FALSE(bench.session_submitted);
}

TEST(SetupEntryTests, AFailedServerStillYieldsAJoinableNetworkWithNoAddress) {
    // §14.2's honest degradation, unchanged by the fix: the access point is up and joinable, and
    // the panel shows no address rather than one that would refuse the connection.
    //
    // The address is still non-empty here because publication succeeded — what the real url()
    // withholds on this path is decided by the server's own state, which is provisioning's
    // concern and is covered where that state lives.
    Bench bench;
    bench.server_already_running = false;
    bench.server_start_succeeds = false;

    EXPECT_EQ(begin(kSteps, &bench, Origin::Deliberate), Outcome::StartedWithoutServer);
    EXPECT_TRUE(bench.session_submitted) << "the network is joinable, so the session is real";
    EXPECT_EQ(bench.store.state().provisioning, ProvisioningPhase::SetupActive);
}

TEST(SetupEntryTests, DeliberateEntryFromReadyPublishesOnlyTheKnownResult) {
    auto bench = reentry_bench();
    ASSERT_TRUE(bench.store.add_observer(&observe_presentation, &bench));
    const auto ready = project(bench.store.state());
    ASSERT_EQ(ready.layer, prd::app_model::PresentationLayer::SubjectPresentation);
    ASSERT_EQ(ready.subject, prd::app_model::SubjectState::Ready);
    ASSERT_EQ(ready.provisioning, ProvisioningPhase::Inactive);

    ASSERT_EQ(begin(kSteps, &bench, Origin::Deliberate), Outcome::Started);
    EXPECT_EQ(bench.during_start, ready);
    ASSERT_EQ(bench.displayed.size(), 1U);
    EXPECT_EQ(bench.displayed.front().provisioning, ProvisioningPhase::SetupActive);
    EXPECT_EQ(bench.displayed.front().setup_reopen_reason, SetupReopenReason::None);
}

TEST(SetupEntryTests, RepeatedDeliberateFailuresKeepTheCauseUntilASuccessfulRetry) {
    auto bench = reentry_bench();
    ASSERT_TRUE(bench.store.add_observer(&observe_presentation, &bench));
    const auto ready = project(bench.store.state());
    ASSERT_EQ(ready.layer, prd::app_model::PresentationLayer::SubjectPresentation);
    ASSERT_EQ(ready.subject, prd::app_model::SubjectState::Ready);
    ASSERT_EQ(ready.setup_reopen_reason, SetupReopenReason::None);

    bench.access_point_start_succeeds = false;
    ASSERT_EQ(begin(kSteps, &bench, Origin::Deliberate), Outcome::AccessPointUnavailable);
    EXPECT_EQ(bench.during_start, ready);
    ASSERT_EQ(bench.displayed.size(), 1U);
    const auto failed = bench.displayed.front();
    EXPECT_EQ(failed.layer, prd::app_model::PresentationLayer::RecoveryOrProvisioning);
    EXPECT_EQ(failed.provisioning, ProvisioningPhase::SetupRequired);
    EXPECT_EQ(failed.setup_reopen_reason, SetupReopenReason::AccessPointStartFailed);
    EXPECT_TRUE(bench.session_discarded);
    EXPECT_FALSE(bench.session_submitted);

    bench.session_discarded = false;
    ASSERT_EQ(begin(kSteps, &bench, Origin::Deliberate), Outcome::AccessPointUnavailable);
    EXPECT_EQ(bench.during_start, failed);
    ASSERT_EQ(bench.displayed.size(), 2U);
    const auto failed_again = bench.displayed.back();
    EXPECT_EQ(failed_again.layer, failed.layer);
    EXPECT_EQ(failed_again.provisioning, failed.provisioning);
    EXPECT_EQ(failed_again.setup_reopen_reason, failed.setup_reopen_reason);
    EXPECT_NE(failed_again.setup_ap_failure_generation, failed.setup_ap_failure_generation);
    EXPECT_TRUE(bench.session_discarded);
    EXPECT_FALSE(bench.session_submitted);

    bench.access_point_start_succeeds = true;
    ASSERT_EQ(begin(kSteps, &bench, Origin::Deliberate), Outcome::Started);
    EXPECT_EQ(bench.during_start, failed_again);
    ASSERT_EQ(bench.displayed.size(), 3U);
    EXPECT_EQ(bench.displayed.back().provisioning, ProvisioningPhase::SetupActive);
    EXPECT_EQ(bench.displayed.back().setup_reopen_reason, SetupReopenReason::None);
    EXPECT_EQ(bench.displayed.back().setup_ap_failure_generation, 0U);
    EXPECT_TRUE(bench.session_submitted);
}

TEST(SetupEntryTests, ConfiguredFailureReturnsOnTheClockEvenWithoutAPrinterObservation) {
    auto bench = reentry_bench();
    bench.store = prd::app_store::Store{prd::test::booted_device()};
    bench.access_point_start_succeeds = false;
    ASSERT_TRUE(bench.store.add_observer(&observe_presentation, &bench));

    ASSERT_EQ(begin(kSteps, &bench, Origin::Deliberate), Outcome::AccessPointUnavailable);
    bench.store.age_observation_if_due(21s - 1us);
    ASSERT_EQ(bench.displayed.size(), 1U);
    EXPECT_EQ(bench.displayed.back().setup_reopen_reason,
              SetupReopenReason::AccessPointStartFailed);

    // Another fact can already have this exact timestamp without settling the failure.
    (void)bench.store.dispatch(Event::provisioning_phase(21s, ProvisioningPhase::SetupRequired));
    bench.store.age_observation_if_due(21s);
    ASSERT_EQ(bench.displayed.size(), 2U);
    EXPECT_EQ(bench.displayed.back().layer, PresentationLayer::SubjectPresentation);
    EXPECT_EQ(bench.displayed.back().provisioning, ProvisioningPhase::Inactive);
    EXPECT_EQ(bench.displayed.back().setup_reopen_reason, SetupReopenReason::None);
    EXPECT_FALSE(bench.store.state().printer.ever_observed);
    EXPECT_FALSE(bench.access_point_up);
    EXPECT_FALSE(bench.session_submitted);
    EXPECT_EQ(bench.submitted_address, "");
    EXPECT_EQ(std::count(bench.calls.begin(), bench.calls.end(), "start_access_point"), 1);
    EXPECT_EQ(std::count(bench.calls.begin(), bench.calls.end(), "open_privileged_window"), 0);

    bench.store.age_observation_if_due(1h);
    EXPECT_EQ(bench.displayed.size(), 2U);
}

TEST(SetupEntryTests, ASecondRealFailureRestartsTheReadWindow) {
    auto bench = reentry_bench();
    bench.access_point_start_succeeds = false;
    ASSERT_EQ(begin(kSteps, &bench, Origin::Deliberate), Outcome::AccessPointUnavailable);

    auto retry_steps = kSteps;
    retry_steps.now = [] { return Timestamp{11s}; };
    ASSERT_EQ(begin(retry_steps, &bench, Origin::Deliberate), Outcome::AccessPointUnavailable);
    bench.store.age_observation_if_due(21s);
    EXPECT_EQ(project(bench.store.state()).setup_reopen_reason,
              SetupReopenReason::AccessPointStartFailed);
    bench.store.age_observation_if_due(31s - 1us);
    EXPECT_EQ(bench.store.state().provisioning, ProvisioningPhase::SetupRequired);
    bench.store.age_observation_if_due(31s);
    EXPECT_EQ(bench.store.state().provisioning, ProvisioningPhase::Inactive);
}

TEST(SetupEntryTests, ASuccessfulRetryAtTheDeadlineKeepsItsRealSessionOpen) {
    auto bench = reentry_bench();
    bench.access_point_start_succeeds = false;
    ASSERT_EQ(begin(kSteps, &bench, Origin::Deliberate), Outcome::AccessPointUnavailable);

    bench.access_point_start_succeeds = true;
    auto retry_steps = kSteps;
    retry_steps.now = [] { return Timestamp{21s}; };
    ASSERT_EQ(begin(retry_steps, &bench, Origin::Deliberate), Outcome::Started);
    bench.store.age_observation_if_due(21s);
    bench.store.age_observation_if_due(22s);
    EXPECT_EQ(bench.store.state().provisioning, ProvisioningPhase::SetupActive);
    EXPECT_EQ(project(bench.store.state()).setup_reopen_reason, SetupReopenReason::None);
    EXPECT_TRUE(bench.session_submitted);
    EXPECT_EQ(bench.submitted_address, "http://192.168.4.1");
    EXPECT_EQ(std::count(bench.calls.begin(), bench.calls.end(), "open_privileged_window"), 1);
}

TEST(SetupEntryTests, ColdFailureAndDeliberateRetryWithoutAPrinterKeepTheReopenPrompt) {
    Bench bench;
    bench.access_point_start_succeeds = false;
    ASSERT_EQ(begin(kSteps, &bench, Origin::ColdBoot), Outcome::AccessPointUnavailable);
    (void)bench.store.dispatch(Event::boot_phase(2s, BootPhase::Ready));

    bench.store.age_observation_if_due(1h);
    EXPECT_EQ(project(bench.store.state()).setup_reopen_reason,
              SetupReopenReason::AccessPointStartFailed);

    auto retry_steps = kSteps;
    retry_steps.now = [] { return Timestamp{1h + 1s}; };
    ASSERT_EQ(begin(retry_steps, &bench, Origin::Deliberate), Outcome::AccessPointUnavailable);
    const auto dispatched = bench.store.statistics().dispatched;
    bench.store.age_observation_if_due(2h);
    EXPECT_EQ(bench.store.statistics().dispatched, dispatched);
    EXPECT_EQ(bench.store.state().provisioning, ProvisioningPhase::SetupRequired);
    EXPECT_EQ(project(bench.store.state()).setup_reopen_reason,
              SetupReopenReason::AccessPointStartFailed);
}

TEST(SetupEntryTests, WifiOnlyConfigurationHasNoMonitoringToReturnTo) {
    auto bench = reentry_bench();
    bench.access_point_start_succeeds = false;
    ConfigurationObservation wifi_only;
    wifi_only.status = ConfigurationStatus::Valid;
    wifi_only.has_wifi_credentials = true;
    wifi_only.printer_configuration_pending = true;
    (void)bench.store.dispatch(Event::configuration_observed(500ms, wifi_only));

    ASSERT_EQ(begin(kSteps, &bench, Origin::Deliberate), Outcome::AccessPointUnavailable);
    bench.store.age_observation_if_due(1h);
    EXPECT_EQ(bench.store.state().provisioning, ProvisioningPhase::SetupRequired);
    EXPECT_EQ(project(bench.store.state()).setup_reopen_reason,
              SetupReopenReason::AccessPointStartFailed);
}

TEST(SetupEntryTests, ADeviceFaultTakesPrecedenceOverAnArmedReturn) {
    auto bench = reentry_bench();
    bench.access_point_start_succeeds = false;
    ASSERT_EQ(begin(kSteps, &bench, Origin::Deliberate), Outcome::AccessPointUnavailable);

    (void)bench.store.dispatch(Event::device_fault(10s, DeviceFaultReason::WifiUnavailable));
    bench.store.age_observation_if_due(1h);
    EXPECT_EQ(project(bench.store.state()).layer, PresentationLayer::DeviceFault);
    EXPECT_EQ(bench.store.state().provisioning, ProvisioningPhase::SetupRequired);
}

TEST(SetupEntryTests, PrintingAndLossKeepTheirNormalFreshnessAfterReturn) {
    auto bench = reentry_bench();
    const auto printing = prd::test::printing_device();
    bench.store = prd::app_store::Store{printing};
    prd::app_store::Store ordinary{printing};
    bench.access_point_start_succeeds = false;
    ASSERT_EQ(begin(kSteps, &bench, Origin::Deliberate), Outcome::AccessPointUnavailable);

    // The elapsed time is accounted for by the normal freshness policy on exit.
    bench.store.age_observation_if_due(21s);
    ordinary.age_observation_if_due(21s);
    EXPECT_EQ(project(bench.store.state()), project(ordinary.state()));
    EXPECT_EQ(bench.store.state().printer.observed_at, printing.printer.observed_at);
    EXPECT_EQ(bench.store.state().demo_return, printing.demo_return);

    bench.store.age_observation_if_due(61s);
    ordinary.age_observation_if_due(61s);
    EXPECT_EQ(project(bench.store.state()), project(ordinary.state()));
    EXPECT_EQ(bench.store.state().loss_episode, ordinary.state().loss_episode);
}

// --- The derivation on its own ------------------------------------------------

TEST(SetupEntryTests, AnUnpublishedAccessPointDerivesNoAddressAtAll) {
    // The state the panel was in during F-B, asserted directly: an empty slot yields an empty
    // address, which is why the row disappeared rather than showing something wrong.
    EXPECT_TRUE(setup_url_for("").empty());
    EXPECT_EQ(setup_url_for(kAccessPoint), "http://192.168.4.1");
}
