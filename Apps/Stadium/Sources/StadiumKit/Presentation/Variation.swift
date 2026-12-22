// Cosmetic variation is a documented function of the recorded seed, role, stable index and channel.
// It never reads the gameplay random stream or the runtime session identifier, and it does not depend
// on draw order, so adding a decoration or relaunching the process leaves earlier choices unchanged.
//
//     key   = FNV-1a 64 over the UTF-8 bytes of role, 0x1F, channel
//     value = SplitMix64 finalizer of (key ^ seed * 0x9E3779B97F4A7C15 ^ index * 0xD1B54A32D192ED03)

enum Variation {
    static func value(seed: Int64, role: String, index: Int, channel: String) -> UInt64 {
        var key: UInt64 = 0xcbf29ce484222325
        for byte in role.utf8 { key = (key ^ UInt64(byte)) &* 0x100000001b3 }
        key = (key ^ 0x1F) &* 0x100000001b3
        for byte in channel.utf8 { key = (key ^ UInt64(byte)) &* 0x100000001b3 }
        var z = key ^ (UInt64(bitPattern: seed) &* 0x9E3779B97F4A7C15) ^ (UInt64(bitPattern: Int64(index)) &* 0xD1B54A32D192ED03)
        z = (z ^ (z >> 30)) &* 0xBF58476D1CE4E5B9
        z = (z ^ (z >> 27)) &* 0x94D049BB133111EB
        return z ^ (z >> 31)
    }

    /// A value in 0..<1.
    static func unit(seed: Int64, role: String, index: Int, channel: String) -> Double {
        Double(value(seed: seed, role: role, index: index, channel: channel) >> 11) / Double(UInt64(1) << 53)
    }

    /// An index in 0..<n; n must be positive.
    static func pick(_ n: Int, seed: Int64, role: String, index: Int, channel: String) -> Int {
        Int(value(seed: seed, role: role, index: index, channel: channel) % UInt64(max(1, n)))
    }
}
