// A package's sound palette for the existing event cues: a voice and a pitch and level relative to the
// approved baseline cues, read from the audio recipes. Field keeps the baseline; Shapes plays its own
// square and triangle voices. One event still makes one cue; the palette only changes how it sounds.

import Foundation

struct AudioPalette: Equatable, Sendable {
    /// Voices the app synthesizes; any other recipe voice keeps the baseline cue's own waveform.
    enum Wave: String, Sendable { case baseline, square, triangle }

    var waves: [SkinRole: Wave]
    /// Frequency ratio and level ratio per audio role against the baseline cue.
    var ratios: [SkinRole: Double]
    var levels: [SkinRole: Double]

    static let baseline = AudioPalette(waves: [:], ratios: [:], levels: [:])

    /// The Field package's pitch (MIDI) and level for each role are the baseline cues' own.
    static let reference: [SkinRole: (pitch: Double, level: Double)] = [
        .audioBeat: (57, 0.5), .audioCrowd: (0, 0.3), .audioRequest: (76, 0.6), .audioContact: (45, 0.7), .audioDecision: (69, 0.6),
        .audioActivity: (64, 0.5),
    ]

    init(waves: [SkinRole: Wave], ratios: [SkinRole: Double], levels: [SkinRole: Double]) {
        self.waves = waves
        self.ratios = ratios
        self.levels = levels
    }

    init(skin: ResolvedSkin?) {
        var waves: [SkinRole: Wave] = [:], ratios: [SkinRole: Double] = [:], levels: [SkinRole: Double] = [:]
        for (role, reference) in Self.reference {
            guard let r = skin?.recipe(role) else { continue }
            let pitch = Double(r.number("pitch", Float(reference.pitch)))
            let level = Double(r.number("level", Float(reference.level)))
            // Unpitched layers keep their spectrum; pitched cues move by semitones from the baseline.
            let ratio = reference.pitch > 0 && pitch > 0 ? pow(2, (pitch - reference.pitch) / 12) : 1
            let gain = reference.level > 0 ? min(2, max(0, level / reference.level)) : 1
            // Recipe numbers are read as Float, so a restated baseline value differs from it by rounding only.
            if abs(ratio - 1) > 1e-5 { ratios[role] = ratio }
            if abs(gain - 1) > 1e-5 { levels[role] = gain }
            if let wave = Wave(rawValue: r.string("voice", "")), wave != .baseline { waves[role] = wave }
        }
        self.init(waves: waves, ratios: ratios, levels: levels)
    }

    var isBaseline: Bool { waves.isEmpty && ratios.isEmpty && levels.isEmpty }

    func ratio(_ role: SkinRole) -> Double { ratios[role] ?? 1 }
    func level(_ role: SkinRole) -> Double { levels[role] ?? 1 }
    func wave(_ role: SkinRole) -> Wave { waves[role] ?? .baseline }

    /// A role's voice after a number of cycles. The baseline closure is the approved cue's own waveform and gets the
    /// cycles unchanged, so Field keeps the baseline's waveforms, pitches and levels.
    func tone(_ cycles: Double, role: SkinRole, baseline: (Double) -> Double) -> Double {
        let k = cycles - cycles.rounded(.down)
        switch wave(role) {
        case .baseline: return baseline(cycles)
        case .square: return k < 0.5 ? 0.75 : -0.75
        case .triangle: return 1.2 * (1 - 4 * abs(k - 0.5))
        }
    }
}
