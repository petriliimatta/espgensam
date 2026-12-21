#pragma once

/// @file const.h
/// @brief Protocol and hardware constants for the Genelec SAM RS485 ("GLM") bus.

#include <cstddef>
#include <cstdint>

namespace esphome {
namespace gensam {

// --- Physical / serial parameters -----------------------------------------
/// Genelec never published the GLM line rate. This figure was measured on a live bus by
/// fitting the bit period to the raw RMT edge intervals: 34.74 ticks at 10 MHz, i.e. 287,773
/// bps, which is 0.079% from 288,000 = 6 x 48 kHz (the monitor DSP sample rate). See
/// docs/glm-protocol-comparison.md section 2 for the measurement and its caveats.
///
/// Earlier releases used 281,250 and worked, as does the independent HLM project at 296,296:
/// the receiver re-synchronizes on every character's start edge and accepts the stop bit at
/// either of two positions, so it tolerates the whole 5.35% span between those two figures.
/// That tolerance is why decode success cannot be used to identify the rate.
static constexpr uint32_t BAUDRATE = 288000;

// --- Wire framing ---------------------------------------------------------
static constexpr uint8_t FRAME_DELIMITER = 0x7E;  ///< End-of-frame delimiter (ASCII '~')
static constexpr uint8_t FRAME_ESCAPE = 0x7D;     ///< Escape prefix byte (ASCII '}')
static constexpr uint8_t ESCAPE_XOR = 0x20;       ///< XOR value for escaped bytes

static constexpr uint8_t NINTH_BIT_FLAG = 0x01;   ///< 9th bit = 1 for address
static constexpr size_t MAX_FRAME_LENGTH = 256;   ///< Safety bound for frame buffer
static constexpr uint32_t TELEMETRY_CONTINUATION_WINDOW_MS = 20; ///< Maximum telemetry continuation delay

// --- Addressing -----------------------------------------------------------
static constexpr uint8_t HOST_ADDRESS = 0x01;
static constexpr uint8_t MONITOR_START_ADDR = 0x02;
static constexpr uint8_t MONITOR_MAX_ADDR = 0xEF;         ///< Last unicast monitor RID before multicast.
static constexpr uint8_t MULTICAST_ADDRESS = 0xF0;  ///< Native RS485 multicast address (0xF0)
static constexpr uint8_t BROADCAST_ADDRESS = 0xFF;  ///< Native RS485 broadcast address (0xFF)

// --- Command opcodes ------------------------------------------------------
static constexpr uint8_t CMD_STATUS = 0x00;           ///< Status/telemetry polling
static constexpr uint8_t CMD_ACK = 0x01;              ///< ACK / response opcode
static constexpr uint8_t CMD_SET_RID = 0x02;          ///< Assign device RID
static constexpr uint8_t CMD_STAY_ONLINE = 0x04;      ///< Keep-alive / stay online
static constexpr uint8_t CMD_SIGNAL_GEN = 0x05;       ///< Signal generator; see the block below
static constexpr uint8_t CMD_QUERY_STATUS = 0x08;     ///< GLMv5 monitor telemetry query
static constexpr uint8_t CMD_REPORT_STATUS = 0x09;    ///< GLMv5 monitor telemetry report
static constexpr uint8_t CMD_COMMAND_REJECTED = 0x10; ///< Reply: command rejected
static constexpr uint8_t CMD_UNSUPPORTED = 0x11;      ///< Reply: unsupported / invalid command
static constexpr uint8_t CMD_VOLUME = 0x1F;           ///< Volume control (24-bit)
static constexpr uint8_t CMD_BAR_CODE = 0x19;         ///< Serial number / barcode query
static constexpr uint8_t CMD_SERVICE = 0x15;          ///< Service prefix: store / restore user settings
static constexpr uint8_t CMD_SOFTWARE_QUERY_SHORT = 0x22; ///< Short system info ("7350A 1 0000 0106 3733")
static constexpr uint8_t CMD_BYPASS = 0x2B;           ///< Bypass / Mute / LED control
static constexpr uint8_t CMD_SWITCH_BYPASS = 0x2D;    ///< Accepted, no effect, no reply; see the block below
static constexpr uint8_t CMD_DSP = 0x10;              ///< DSP parameter update (PEQ, delay, level)
static constexpr uint8_t CMD_NET_SETTINGS = 0x17;     ///< 17 01 = use stored settings, not DIP switches
static constexpr uint8_t CMD_SOFTWARE_QUERY = 0x39;   ///< Long system info: model, firmware version
static constexpr uint8_t CMD_NAMES_USER = 0x51;       ///< User name/notes; 01 writes notes, 81 reads notes
static constexpr uint8_t CMD_WAKEUP = 0x3A;           ///< ISS settings and wakeup / standby control
static constexpr uint8_t CMD_BASS_MANAGE_XO = 0x3B;   ///< Bass management: crossover in Hz, or CROSSOVER_FULL_BAND
static constexpr uint8_t CMD_BASS_ANALOG_FILTER = 0x3C; ///< Analogue bass high-pass; see the block below
static constexpr uint8_t CMD_BASS_BYPASS = 0x3D;      ///< Bass-management crossover bypass; see the block below
static constexpr uint8_t CMD_SUB_LFE_LEVEL = 0x3E;    ///< Subwoofer LFE level; see the block below
static constexpr uint8_t CMD_SELECT_AUDIO_SOURCE = 0x40; ///< Audio source selection & AES3 channel assignment
static constexpr uint8_t CMD_DIGISUM_GAIN = 0x42;     ///< Subwoofer digital-sum gain; see the block below
static constexpr uint8_t CMD_GROUP_DELAY = 0x43;      ///< Group-delay setting; not on 1.10-1.12 firmware
static constexpr uint8_t CMD_BASS_EXTENSION_XO = 0x4B; ///< Bass-extension crossover; unit unconfirmed
static constexpr uint8_t CMD_BYPASS_FILTERS = 0x53;   ///< Filter bypass; see FILTER_BYPASS_* below
static constexpr uint8_t CMD_DIP_SWITCH = 0x55;       ///< DIP-switch word query / report
static constexpr uint8_t CMD_DISCOVERY = 0xFE;        ///< Monitor discovery ping

/// CMD_DIP_SWITCH sub-command: read the current/previous DIP words and auxiliary level word.
static constexpr uint8_t DIPSW_READ_STATUS = 0x84;
/// DIP word bit that disables the monitor's front LEDs.
static constexpr uint32_t DIPSW_LED_DISABLE_MASK = 0x00000040;

// --- CMD_SERVICE (0x15) sub-commands -------------------------------------
/// @name Service sub-commands
///
/// 0x15 is a prefix, not a command of its own: the byte after it selects the operation, and the
/// second byte is its argument. Named after the firmware's own identifiers (Genelec GLM bus
/// decoding guide v3.0, sections 6.4 and 6.6).
///@{
/// 15 33 [n]: write the working settings to stored profile n (0-3). GLM follows every ISS or
/// standalone-setting edit with 15 33 00. Changing a speaker's stored profile outlives this
/// component, so nothing here sends it; make_store_user_params() exists for tests and decoding.
static constexpr uint8_t SERVICE_STORE_USER_PARS = 0x33;
/// 15 34 [n]: load stored profile n. 0xFC-0xFF instead *erase* a profile and restart the
/// speaker, so this must never be sent with an unchecked argument. Named only for decoding.
static constexpr uint8_t SERVICE_RESTORE_USER_PARS = 0x34;
/// Profile 0, the one a speaker loads at start-up.
static constexpr uint8_t SERVICE_PROFILE_DEFAULT = 0x00;
static constexpr const char *SPEAKER_SETTINGS_OPTION = "Speaker settings"; ///< Restore stored profiles, not a preset.
/// Reply deadline for serialized note/profile storage, including potentially slow flash ACKs.
static constexpr uint32_t SPEAKER_SETTINGS_REPLY_TIMEOUT_MS = 500; ///< Restore stored profiles, not a preset.
///@}

// --- Opcodes GLM sends that this component does not -----------------------
/// @name Observed but unsent opcodes
///
/// These are named so that a reader of a bus capture is not left staring at raw bytes. Each is
/// emitted by an OEM GLM adapter, each has a payload that never varies across the five captures
/// in captures/, and none is transmitted here. docs/glm-group-apply.md has the full argument and
/// the frame-by-frame position of each within a group push. The firmware names and meanings
/// come from the Genelec GLM bus decoding guide v3.0 (sections 6.4 and 6.6); see
/// docs/glm-bus-guide-reconciliation.md for how they line up with the captures.
///
///  - CMD_SIGNAL_GEN (0x05): the signal generator. GLM sends exactly one frame of it, per
///    speaker, at the head of every group push: the 13-byte "stop generator / restore" payload
///    04 00 00 00 FF FF EA 00 01 90 00 02 DA, identical in all 35 occurrences. **When a signal
///    generator feature is added here, the group push must send this frame the same way**, so
///    that a generator left running by an earlier operation cannot survive a group switch.
///  - CMD_SWITCH_BYPASS (0x2D): always FF 2D 00, and only when the GLM app connects, paired
///    with a broadcast CMD_BASS_BYPASS. The firmware implements it as an empty handler: it is
///    accepted, does nothing and is not answered. It is not part of a group push.
///  - CMD_BASS_BYPASS (0x3D): always 00 00. 3D 00 01 switches the speaker to its bypass
///    crossover set and any other value restores the stored one, so the 00 00 GLM sends is a
///    "bass management on" reassertion, not an input-select latch as it was once read. In a
///    single-device configuration it sits immediately before CMD_SELECT_AUDIO_SOURCE; in a group
///    push GLM sweeps it across every speaker at the close.
///  - CMD_BASS_ANALOG_FILTER (0x3C) and CMD_DIGISUM_GAIN (0x42): always 00 00, and in every
///    observed frame **only ever addressed to the subwoofer**. 0x3C switches the 85 Hz analogue
///    bass high-pass (on 1.12.2 firmware it has no effect); 0x42 is the digital-sum gain, default
///    0. Both are single bytes the firmware stores with the user settings. Neither is an LFE
///    field: 0x42 stayed 00 00 across a controlled change of LFE_Level, and 0x3C stayed 00 00
///    while LFE_CrossoverFrequency(Hz) was 120. See docs/glm-group-apply.md.
///  - CMD_GROUP_DELAY (0x43) and CMD_BASS_EXTENSION_XO (0x4B): in the firmware's command table
///    but never seen in a capture of ours.
///@}

// --- Subwoofer LFE level (CMD_SUB_LFE_LEVEL) ------------------------------
/// @name LFE level encoding
///
/// The LFE channel is the discrete ".1" feed of a surround mix, separate from the bass
/// management that redirects low frequencies out of the main channels. A GLM setup file gives
/// a subwoofer four LFE fields; three of them are accounted for and this is one:
///
///  - `LFE_Level` and `LFE_+10` are **summed into this single opcode** as decibels.
///  - `LFE_Channel` is not sent here at all: it is the sub-channel byte of the subwoofer's
///    *second* CMD_SELECT_AUDIO_SOURCE frame, i.e. input 1 carries the LFE feed. When the
///    program input would be the A+B sum it is narrowed to the channel the LFE is not on,
///    since the sum would otherwise carry the LFE content twice.
///  - `LFE_CrossoverFrequency(Hz)` appears nowhere on the wire. GLM fixes it at 120 Hz, the
///    standard LFE bandwidth limit, and offers no way to change it.
///
/// The payload is two bytes. The first is always 0x00; the second is the level as a **signed
/// 8-bit integer number of decibels**, which is *not* sign-extended into the first byte -- a
/// value of -4 dB goes out as `00 FC`, not `FF FC`.
///
/// Settled by two captures of the same group differing in exactly one field: with
/// `LFE_Level:-4` the payload was `00 06` when `LFE_+10:1` and `00 FC` when `LFE_+10:0`. The
/// delta of exactly 10 between them is what pins the unit as decibels and the flag's
/// contribution as +10 dB, independently of how the absolute values are read.
///@{
/// First payload byte of a CMD_SUB_LFE_LEVEL frame. Always 0x00, including for negative levels.
static constexpr uint8_t LFE_LEVEL_PAD = 0x00;

/// Decibels contributed by the setup file's `LFE_+10` flag when set.
static constexpr float LFE_PLUS_10_DB = 10.0f;

/// Bounds of the wire field, which is a signed byte. Whole decibels is not only what the field
/// can hold but what GLM's own LFE level control offers, so nothing is lost in rounding to it.
/// The bounds themselves are still the encoding's own rather than that control's range, which
/// has not been swept: anything narrower would be invented.
static constexpr float MIN_LFE_LEVEL_DB = -128.0f;
static constexpr float MAX_LFE_LEVEL_DB = 127.0f;
///@}

// --- Audio source parameters (CMD_SELECT_AUDIO_SOURCE) --------------------
static constexpr uint8_t SOURCE_ANALOG = 0x01;        ///< Analog input
static constexpr uint8_t SOURCE_DIGITAL_AES3 = 0x02;  ///< Digital AES3 (AES/EBU) input

static constexpr uint8_t AES3_CHANNEL_A = 0x01;       ///< Sub-channel A (Left)
static constexpr uint8_t AES3_CHANNEL_B = 0x02;       ///< Sub-channel B (Right)
static constexpr uint8_t AES3_CHANNEL_SUM = 0x03;     ///< Sub-channel A+B summed mono (Subwoofer)

// --- Audio source switching transient volume parameters -------------------
/// GLM minimum volume payload bytes (digital silence / -130 dBFS during source switching).
static constexpr uint8_t VOLUME_PAYLOAD_SILENCE[3] = {0x00, 0x00, 0x02};

// --- CMD_DSP (0x10) sub-commands -------------------------------------------
/// @name DSP parameter sub-commands
///
/// 0x01 and 0x02 were both settled by capturing GLM switching a calibrated system between
/// three groups; see docs/glm-protocol-comparison.md.
///
///  - 0x01 carries [sub-command, 3-byte level] in the same linear-gain encoding as
///    CMD_VOLUME. Sub-command 0x00 is the **level compensation**, not the "max level
///    restriction" the protocol specification labels it: across three captured groups its
///    value tracked the setup file's Level_Sensitivity exactly, at -1.9258 dB, -8.3783 dB and
///    0.0 dB, nowhere near that setup's global -20 dB volume limit. It is not purely
///    per-device, though: a later capture of a group carrying Group_Sensitivity:-0.3 over
///    Level_Sensitivity:0 put -0.3 dB on the wire to every speaker, so the field is the **sum
///    of the device's own calibration trim and the group's offset**, and the .sam importer
///    adds the two for that reason.
///    Sub-command 0x09 is emitted by GLM on every device with a constant 0x000000 payload,
///    and this component does not send it. The firmware reads it as the level in 0.1 dB steps
///    (the GLM bus decoding guide v3.0, section 11.1); what GLM means by zeroing it in every
///    apply is not known. It is not a stray: all 28 occurrences across the captures follow a
///    0x00 frame immediately, one for one, so the pair travels together.
///  - 0x02 carries a 4-byte big-endian time-of-flight delay as a sample count **at 48 kHz on
///    every device class**, which resolves the 4x ambiguity the specification flags for
///    subwoofers. On a subwoofer the value is the AutoPhase result expressed as a delay:
///    round(((phase_degrees mod 360) / 360) / crossover_hz * 48000) reproduced all three
///    captured groups exactly (289, 267 and 67 samples). In those captures the setup file's
///    Time-of-flight_Compensation was zero; where it is set, GLM sends round(ms * 48) (0.85 ms
///    was captured as 41 samples). How the two combine comes from an unofficial description of
///    GLM, not Genelec documentation, and is not yet captured: GLM sums the time of flight, the
///    phase delay (subwoofers only, and only with a crossover) and Video_Delay in milliseconds,
///    caps the sum per device class (see MAX_DELAY_SAMPLES), and rounds once.
///@{
static constexpr uint8_t DSP_SUB_LEVEL = 0x01;  ///< Level compensation / boundaries.
static constexpr uint8_t DSP_SUB_DELAY = 0x02;  ///< Time-of-flight delay, samples at 48 kHz.
static constexpr uint8_t DSP_SUB_PEQ = 0x0E;    ///< Parametric EQ band coefficients.
///@}

/// DSP_SUB_LEVEL sub-command selecting the per-device level compensation.
static constexpr uint8_t DSP_LEVEL_COMPENSATION = 0x00;

/// DSP_SUB_LEVEL sub-command GLM pairs 1:1 with DSP_LEVEL_COMPENSATION, payload always 0x000000:
/// the level in 0.1 dB steps. Never sent, and deliberately not decoded.
static constexpr uint8_t DSP_LEVEL_TENTHS_DB = 0x09;

/// Timebase of a DSP_SUB_DELAY sample count, independent of the device's PEQ design rate.
static constexpr uint32_t DSP_DELAY_RATE_HZ = 48000;

/// Number of parametric EQ slots per device; wire indices run 0x00..PEQ_MAX_INDEX.
static constexpr uint8_t PEQ_BAND_COUNT = 20;
static constexpr uint8_t PEQ_MAX_INDEX = PEQ_BAND_COUNT - 1;  ///< 0x13.

/// @name PEQ design sample rates
///
/// A biquad only means anything relative to the rate it was designed at, and Genelec does not
/// use one rate across the range. Both values are confirmed: from a setup file, where every
/// subwoofer band carries SR:12000 and every two-way band SR:48000, and from a bus capture in
/// which coefficients designed at those rates reproduce GLM's exactly. Designing at the wrong
/// one shifts every filter by the ratio, so a 40 Hz notch lands at 160 Hz.
///
/// The 83x1 series is reported to run a 96 kHz DSP path and has never been captured. Rather
/// than guess, monitors carry an optional override; see GenSAMMonitorBinding::peq_design_rate.
///@{
static constexpr uint32_t PEQ_RATE_SUBWOOFER_HZ = 12000;
static constexpr uint32_t PEQ_RATE_DEFAULT_HZ = 48000;
///@}

/// Trailing type/flag byte of a CMD_DSP PEQ frame. Only 0x00 has ever been observed.
static constexpr uint8_t PEQ_TYPE_FLAG_ACTIVE = 0x00;

/// CMD_NET_SETTINGS payload GLM sends before every block of DSP settings. The firmware takes it
/// as "use the stored settings and ignore the DIP switches" (17 00 resumes the switches); it is
/// the same flag as the DIP word's "Stored" bit.
static constexpr uint8_t NET_SETTINGS_USE_STORED = 0x01;

// --- Bass management crossover parameters ----------------------------------
static constexpr uint16_t DEFAULT_CROSSOVER_HZ = 85;  ///< Factory default bass management crossover frequency (Hz)
static constexpr uint16_t MIN_CROSSOVER_HZ = 50;      ///< Minimum allowable crossover frequency (Hz)
static constexpr uint16_t MAX_CROSSOVER_HZ = 120;     ///< Maximum allowable crossover frequency (Hz)
static constexpr uint16_t CROSSOVER_STEP_HZ = 5;      ///< Supported Genelec crossover frequency step resolution (Hz)

/// CMD_BASS_MANAGE_XO word that turns bass management off: the speaker plays full band, for a
/// system with no subwoofer.
static constexpr uint16_t CROSSOVER_FULL_BAND = 0x0001;

// --- Per-device level trim and time-of-flight delay ------------------------
/// @name Level trim bounds
///
/// A GLM setup file writes Calibration_Level: -999 for "not calibrated", so a value that
/// leaks through would mute the speaker rather than trim it. The -60 dB floor safely clamps
/// that sentinel while remaining far below any real AutoCal trim; the group schema picks it too.
///
/// The ceiling is unity. Level compensation is attenuation only: make_level() clamps positive
/// decibels to 0 dB, so there is nothing above it to offer.
///@{
static constexpr float MIN_LEVEL_DB = -60.0f;   ///< Minimum per-device level trim (dB).
static constexpr float MAX_LEVEL_DB = 0.0f;     ///< Unity; attenuation only.
static constexpr float LEVEL_STEP_DB = 0.1f;    ///< Adjustment resolution offered in Home Assistant (dB).
///@}

/// @name Delay ceilings
///
/// GLM caps a subwoofer's total delay at 200 ms and a monitor's at 85 ms. Both figures come
/// from an unofficial description of GLM, not from Genelec documentation or a capture.
/// MAX_DELAY_SAMPLES is the larger of the two, used wherever the device class is not known
/// (the Home Assistant range, the group schema, a speaker whose model is not yet read).
///@{
static constexpr uint32_t MAX_DELAY_SAMPLES = 9600;          ///< 200 ms; subwoofers.
static constexpr uint32_t MAX_MONITOR_DELAY_SAMPLES = 4080;  ///< 85 ms; everything else.
static constexpr float MAX_DELAY_MS = 200.0f;  ///< MAX_DELAY_SAMPLES in milliseconds.
///@}

/// @brief Delay ceiling for a device class.
/// @param subwoofer True for a subwoofer.
/// @return MAX_DELAY_SAMPLES for a subwoofer, otherwise MAX_MONITOR_DELAY_SAMPLES.
inline constexpr uint32_t max_delay_samples(bool subwoofer) {
  return subwoofer ? MAX_DELAY_SAMPLES : MAX_MONITOR_DELAY_SAMPLES;
}

// --- ACK status values ----------------------------------------------------
static constexpr uint8_t ACK_OK = 0x2D;               ///< Positive ACK
static constexpr uint8_t ACK_ERROR = 0x2E;            ///< Negative ACK

// --- CMD_REPORT_STATUS (0x09) one-byte telemetry events -------------------
/// @name Telemetry event tags
///@{
static constexpr uint8_t TELEMETRY_EVENT_PROTECTION_STARTED = 0x02;
static constexpr uint8_t TELEMETRY_EVENT_PROTECTION_ENDED = 0x03;
static constexpr uint8_t TELEMETRY_EVENT_CLIPPING = 0x04;
static constexpr uint8_t TELEMETRY_EVENT_FACTORY_LOCK_OPENED = 0x05;
static constexpr uint8_t TELEMETRY_EVENT_DIGITAL_INPUT_UNAVAILABLE = 0x06;
static constexpr uint8_t TELEMETRY_EVENT_DIGITAL_INPUT_AVAILABLE = 0x07;

/// @brief Test whether a 0x09 payload byte is a one-byte telemetry event tag.
/// @param b Candidate payload byte.
/// @return True for event tags 0x02 through 0x07.
inline bool is_telemetry_event_tag(uint8_t b) {
  return b >= TELEMETRY_EVENT_PROTECTION_STARTED && b <= TELEMETRY_EVENT_DIGITAL_INPUT_AVAILABLE;
}
///@}

// --- LED colors (used with CMD_BYPASS) -----------------------------------
static constexpr uint8_t LED_GREEN = 0;
static constexpr uint8_t LED_RED = 1;
static constexpr uint8_t LED_OFF = 2;
static constexpr uint8_t LED_YELLOW = 3;

// --- CMD_BYPASS (0x2B) control bit flags -----------------------------------
static constexpr uint8_t BYPASS_MUTE_MASK = 0x01;          ///< Bit 0: Mute (1 = muted, 0 = unmuted)
static constexpr uint8_t BYPASS_LED_COLOR_MASK = 0x06;     ///< Bits 1-2: LED Color ((color << 1) & 0x06)
static constexpr uint8_t BYPASS_LED_PULSING_MASK = 0x08;   ///< Bit 3: LED Pulsing / Blink (1 = pulsing)
static constexpr uint8_t BYPASS_INVERT_LED_MASK = 0x10;    ///< Bit 4: Invert LED enable
static constexpr uint8_t BYPASS_LED_ENABLED_VALUE = 0x04;  ///< Observed 0x2B live setting: LED enabled
static constexpr uint8_t BYPASS_LED_DISABLED_VALUE = 0x08; ///< Observed 0x2B live setting: LED disabled

// --- CMD_WAKEUP (0x3A) control parameters ---------------------------------
/// The first payload byte's low five bits select the sub-command and bit 7 makes it a read.
static constexpr uint8_t WAKEUP_OP_ISS_SLEEP_DELAY = 0x01; ///< ISS sleep delay, BE32 minutes
static constexpr uint8_t WAKEUP_OP_ISS_THRESHOLD = 0x02;   ///< ISS threshold, BE32 two's-complement dBu
static constexpr uint8_t WAKEUP_OP_POWER = 0x03;           ///< Power sub-command byte; read = ISS state
static constexpr uint8_t WAKEUP_OP_ISS_LEVEL = 0x04;       ///< ISS input level, BE32 dBu; read only
static constexpr uint8_t WAKEUP_READ_FLAG = 0x80;          ///< Bit 7 of the sub-command: read
static constexpr uint8_t ISS_STATE_AWAKE = 0x01;           ///< 3A 83 reply: amplifiers up
static constexpr uint8_t ISS_STATE_STANDBY = 0x02;         ///< 3A 83 reply: hard standby
static constexpr uint8_t ISS_STATE_SLEEP = 0x03;           ///< 3A 83 reply: ISS sleep
/// 3A 84 reply with no input at all: the word's floor, below every possible threshold.
static constexpr int32_t ISS_LEVEL_SILENCE = INT32_MIN;
/// A speaker drops its session ID 2600 ms after the last valid frame on the bus, broadcasts
/// included, and only then answers RACE again. Waited out, with margin, before rediscovery
/// can follow frames that assigned an ID.
static constexpr uint32_t SESSION_LAPSE_MS = 3000;
static constexpr uint8_t WAKEUP_OP_ISS_LED = 0x06;    ///< ISS monitor LED enable sub-command
static constexpr uint8_t ISS_LED_ENABLED = 0x00;      ///< 0x3A 06 value: LEDs on
static constexpr uint8_t ISS_LED_DISABLED = 0x01;     ///< 0x3A 06 value: LEDs off
static constexpr uint8_t WAKEUP_VAL_ON_1 = 0x7F;      ///< Power ON / Wakeup phase 1
static constexpr uint8_t WAKEUP_VAL_ON_2 = 0x01;           ///< Power ON / Wakeup phase 2
static constexpr uint8_t WAKEUP_VAL_STANDBY_1 = 0x02;      ///< Standby / Sleep phase 1 (prepare)
static constexpr uint8_t WAKEUP_VAL_STANDBY_2 = 0x00;      ///< Short-press/toggle request, not stable power state

// --- ISS sleep delay and sensitivity (CMD_WAKEUP 01 / 02) --------------------
/// @name ISS settings
///
/// Intelligent Signal Sensing puts a speaker to sleep after its input has stayed below a
/// threshold for the sleep delay. Encodings from the GLM bus decoding guide v3.0, section 11.2,
/// which also gives verified example frames; tests/test_dsp_frame.cpp reproduces them.
///
///  - The delay is minutes as a big-endian 32-bit word, clamped by the firmware to 14400.
///    ISS_SLEEP_DELAY_NEVER disables sleeping altogether.
///  - The threshold is dBu as a big-endian 32-bit two's-complement word. GLM offers only the
///    three sensitivity presets below; the firmware accepts -80..-35 dBu.
///  - Every status query (0x08) resets the idle timer, which is why the hub runs the sleep
///    policy itself (hub.h section 8).
///
/// GLM follows each edit with SERVICE_STORE_USER_PARS. This component stores only on an explicit
/// user request. Otherwise a speaker reloads its saved values on restart/wake, and the ESP
/// discards applied overlays rather than re-sending them at discovery.
///@{
static constexpr uint32_t ISS_SLEEP_DELAY_NEVER = 0xFFFFFFFF;
static constexpr uint32_t ISS_SLEEP_DELAY_MAX_MIN = 14400;
static constexpr int32_t ISS_THRESHOLD_LOW_DBU = -61;     ///< Low sensitivity
static constexpr int32_t ISS_THRESHOLD_MEDIUM_DBU = -68;  ///< Medium sensitivity
static constexpr int32_t ISS_THRESHOLD_HIGH_DBU = -75;    ///< High sensitivity
///@}

// --- Filter bypass (CMD_BYPASS_FILTERS 0x53) --------------------------------
/// @name Filter bypass masks
///
/// 53 00 [mask] (guide v3.0, section 10.3). The masks are separate commands, not bits to
/// combine: a speaker holds one bypass at a time, and FILTER_BYPASS_NONE clears it. Only the
/// phase-correction mask is exposed. The other bypasses every remaining audio filter, which is
/// a factory-test state rather than a listening one.
///@{
static constexpr uint8_t FILTER_BYPASS_NONE = 0x00;
static constexpr uint8_t FILTER_BYPASS_PHASE_EQ = 0x01;   ///< Group-delay (phase-correction) FIR
static constexpr uint8_t FILTER_BYPASS_OTHER = 0x02;      ///< All other audio filters; never sent
///@}

// --- Supply-rail telemetry (tags 0x88 / 0x89) -------------------------------
/// @name Supply-rail conversion
///
/// Three-way models report two supply monitors as a percentage of each rail's span; the volts
/// are base + percent / 100 * span (guide v3.0, appendix B.3). The 9301B and 9401A use a
/// different low-rail formula, but neither is a monitor this component targets.
///@{
static constexpr float PSU_MAIN_BASE_V = 35.0f;
static constexpr float PSU_MAIN_SPAN_V = 23.0f;
static constexpr float PSU_LOW_BASE_V = 9.0f;
static constexpr float PSU_LOW_SPAN_V = 21.0f;
///@}

}  // namespace gensam
}  // namespace esphome
