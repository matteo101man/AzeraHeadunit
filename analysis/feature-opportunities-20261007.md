# New feature opportunities for the 2013 US Hyundai Azera

Research date: October 7, 2026. This is a feasibility assessment, not an installation or a claim that the proposed features work in the car. Prioritizes retaining the original head unit and avoiding dashboard removal.

## What the project establishes

The strongest current evidence is in `Azera-Safe-Launcher-Handoff.md`, including its later October 7 updates. It supersedes older status statements in `Azera-Codex-Context.md`.

- Native Windows CE ARM homebrew and OEM integration have been exercised. Physical car logs include exact Hey Jarvis recognition and volume-up recognition. Reliability and revised physical audio/window behavior still need testing.
- Radio, sound, display, clock, and vehicle/climate status interfaces are documented in `analysis/vehicle-control-capabilities.md`. Decoded exports and emulator tests are not proof of physical operation for every command.
- Current Bluetooth work does not establish complete pairing/device selection, explicit remote play/pause, music-source routing, or song metadata. Existing mute-based stop/resume must not be described as pausing a phone's playback timeline.
- Existing GPS hardware is established; a verified shared position subscription for homebrew is not.
- The physical Wi-Fi report found no active network bindings or confirmed WLAN adapters. Generic networking files do not prove a usable connection.
- No native fuel-level getter, general ECU-control interface, or HVAC actuator setters have been established.

These findings favor small native features first. A phone or companion computer could later handle internet services, but connecting it to the head unit is a separate engineering milestone.

## Ranked opportunities

### 1. Custom offline voice routines

Examples: “Jarvis, night mode” applies a selected brightness and volume; “conversation mode” temporarily reduces audio and later restores the previous level; “my station” requests a stored radio preset. The new feature is user-defined phrases and grouped actions, extending the existing custom wake-word work. Factory voice recognition itself is not new.

No extra hardware is expected for a basic version. Implement a small command vocabulary and explicit routine state. Confirm each underlying operation on the car and preserve factory call, voice, navigation, and reverse priorities. Dynamic spoken answers are a separate TTS/audio-routing milestone; recognition success alone does not prove them. Estimated feasibility: high for bounded routines, subject to current mic/audio reliability.

### 2. Personal sound and display profiles

Save named combinations such as Podcast, Driver Only, Passengers, and Night: volume, balance/fader, supported tone settings, and brightness. Profiles could be selected by touch or voice. Their novelty is coordinated recall and customization; EQ, fader, and dimming already existed.

No extra hardware expected. Gate settings by actual amplifier support, read back state, and avoid restoring a loud preset unexpectedly. Do not promise independent per-speaker DSP, time alignment, or new amplifier capabilities. Estimated feasibility: high relative to other candidates.

### 3. Unified vehicle-status page and event history

Display confirmed climate settings, outside-temperature data where available, illumination, source, and selected head-unit status in one coherent screen. Add a timestamped history useful for diagnosing source switches and audio interruptions. Hide unavailable fields.

No extra hardware expected for fields already forwarded to the head unit. Validate units, freshness, and actual fitted features. This could report climate state; it cannot yet change temperature or fan speed. It is not a general engine-health monitor. Estimated feasibility: medium-high.

### 4. Voice bookmarks, maintenance notebook, and ownership history

Start with a locally stored service log, date reminders, and one-tap or voice “mark this moment” events. Later attach GPS coordinates to events such as a scenic stop or troublesome intersection. USB export makes records usable on a computer.

Basic records require no added hardware. Mileage reminders initially require manual odometer entry; no verified odometer feed is assumed. GPS bookmarks depend on item 5. Reliable reminders must handle invalid startup time. Estimated feasibility: high for manual records; medium for automatic context.

### 5. Private trip recorder and GPS dashboard

Add breadcrumb trails, trip duration/distance estimates, heading, fix status, and the last valid position saved before shutdown. Export GPX for reviewing trips. A parked-location record on the head unit is not a remote phone locator until synchronization exists.

Existing GPS hardware may suffice. First decode a shared OEM position stream with timestamps, units, and validity; do not seize the OEM GPS serial port. GPS distance is not a certified odometer. Estimated feasibility: medium, blocked on the position interface.

### 6. Independent offline maps with personal POIs

A separate map application could use newer map data, personal saved places, and custom presentation without rewriting Hyundai's proprietary map files. Navigation already existed; the new capability would be independent data updates and customization.

Navit provides a concrete Windows CE research lead, including device-specific caveats. Its documentation does not establish compatibility with this Azera. First test a small offline map with synthetic coordinates, then a verified GPS feed; routing and spoken guidance are later milestones. CPU, memory, display, storage, and startup coexistence require measurement. [Navit WinCE documentation](https://navit.readthedocs.io/en/latest/user/platforms/maintained/wince.html), [Navit project](https://www.navit-project.org/index.html).

### 7. Owner-controlled connected dashboard

A modern phone or companion device could fetch weather, calendar summaries, traffic, destination search, and home-automation status, then send small records to the native CE interface. An “arriving home” command could trigger an explicitly configured household routine.

This architecture is an inference, not a demonstrated integration. Its first requirement is a bidirectional data link with a compatible driver/protocol. Bluetooth music is not such a link. Let the modern device handle web authentication and current internet protocols. Home Assistant documents webhook triggers, providing a real integration option once connectivity exists. [Home Assistant automation triggers](https://www.home-assistant.io/docs/automation/trigger/#webhook-trigger).

Hyundai lists all 2012–2014 Bluelink-equipped vehicles under the 2G sunset. This would be a separate owner-controlled service, not software revival of the old modem or a replacement for emergency response services. Some connected functions were previously offered by Bluelink; their new value is current connectivity and customization. [Hyundai network-discontinuation notice](https://owners.hyundaiusa.com/us/en/resources/blue-link/2g-3g-wireless-service-update).

### 8. Live engine data and diagnostic history

With an external OBD interface, a companion app could collect supported temperatures, RPM, trouble codes, freeze frames, and other live parameters. The distinctive addition would be trends, explanations, and integration with the custom screen.

Two separate proofs are required: which parameters this exact car supports, and how to transfer them to CE. OBDLink documents generic diagnostics and Hyundai/Kia enhanced coverage, but this is not a guarantee of every Azera PID or a CE driver. Fuel percentage, transmission temperature, individual tire pressures, and remaining range must not be promised without exact support evidence. [OBDLink coverage explanation](https://support.obdlink.com/support/solutions/articles/43000705533), [OBDLink app](https://www.obdlink.com/obd-apps/obdlink-app/).

### 9. CarPlay on the original screen

Potentially a major upgrade, but lower confidence than all the native features above. Requires a compatible receiver implementation or external receiver, plus a demonstrated display/data path, touch forwarding, audio, and microphone routing. Apple's documentation describes the dedicated USB or wireless transport requirements; existing iPod and Bluetooth support are insufficient evidence. [Apple receiver-system presentation](https://developer.apple.com/videos/play/wwdc2017/717/).

The existing project's historical WinCE dongle lead remains unverified. The vendor page could not be fetched successfully during this review. Do not recommend a purchase based on that lead. A phone-backed custom dashboard carrying small records is technically less demanding than full CarPlay video, but its data connection is still unresolved.

## Features not supported by current evidence

Software alone does not establish remote start/locks/windows, HVAC actuation, adaptive cruise control, lane centering, automatic parking, blind-spot sensing, or a 360-degree camera system. Optional firmware libraries do not establish fitted sensors or actuators. Camera recording also requires actual frame access, an encoder and measured storage throughput; showing the existing camera does not prove those capabilities.

## Recommended sequence

1. Confirm the current homebrew's physical audio, mic, window, and reverse-camera coexistence.
2. Add custom offline routines, sound/display profiles, and a small status page.
3. Prove shared GPS access, then trip records and an offline-map prototype.
4. Establish a small, reliable companion-data link before pursuing weather, OBD dashboards, or other connected features.
5. Treat CarPlay as a separate feasibility project with explicit hardware and performance gates.

No firmware, installer, USB contents, or vehicle settings were modified for this research.
