#if canImport(UIKit)
import SwiftUI
import StadiumCore
import WhaleKartCore
import CrowdCore
import StadiumGame

public struct StadiumRootView: View {
    @State private var session = StadiumSession()
    @State private var readiness = StadiumSceneReadiness()
    @State private var sceneReady = false
    @State private var isVisible = false
    @Environment(\.scenePhase) private var scenePhase
    @Environment(\.accessibilityReduceMotion) private var reduceMotion

    public init() {}

    public var body: some View {
        ZStack {
            StadiumSplash.blue.ignoresSafeArea()
            if session.skin != nil {
                ZStack {
                    RideView(session: session, readiness: readiness, onSceneReady: sceneDidBecomeReady)
                        .ignoresSafeArea()
                    VStack(spacing: 6) {
                        TopBar(session: session)
                        Spacer()
                    }
                    .padding(.horizontal, 10)
                    .padding(.top, 4)
                }
                .allowsHitTesting(sceneReady)
                .accessibilityHidden(!sceneReady)
                StadiumSplash(isReady: sceneReady)
            } else {
                // Neither the chosen package nor Field validated: never start with missing bindings.
                SkinRecoveryView(session: session)
            }
        }
        .onAppear {
            isVisible = true
            session.reducedMotion = reduceMotion
            OrientationLock.apply()
            if sceneReady && scenePhase == .active { session.start() }
        }
        .onDisappear {
            isVisible = false
            session.releaseEverything()
            session.stop()
        }
        .onChange(of: reduceMotion) { _, reduce in session.reducedMotion = reduce }
        .onChange(of: scenePhase) { _, phase in
            // Backgrounding may omit touch-end events; cancel held input before stopping.
            if phase == .active {
                if isVisible && sceneReady { session.start() }
            } else {
                session.releaseEverything()
                session.stop()
            }
        }
    }

    private func sceneDidBecomeReady() {
        guard !sceneReady else { return }
        sceneReady = true
        // A queued frame callback can arrive after onDisappear but before the
        // UIKit host is dismantled. Retain readiness without restarting offscreen.
        if isVisible && scenePhase == .active { session.start() }
    }
}

/// The accessible recovery screen: what failed, by package, revision, role and reason, and a retry.
struct SkinRecoveryView: View {
    let session: StadiumSession

    var body: some View {
        VStack(spacing: 16) {
            Text("Stadium can\u{2019}t start")
                .font(.title2.bold())
                .accessibilityAddTraits(.isHeader)
            Text("The appearance packages did not pass their checks, so the ride has not started.")
                .multilineTextAlignment(.center)
            ScrollView {
                VStack(alignment: .leading, spacing: 8) {
                    ForEach(Array(session.skinStaging.failures.enumerated()), id: \.offset) { _, failure in
                        Text(failure.description)
                            .font(.footnote.monospaced())
                    }
                }
            }
            .frame(maxHeight: 220)
            Button("Try Again") { session.retrySkin() }
                .buttonStyle(.borderedProminent)
                .accessibilityHint("Checks the bundled appearance packages again")
        }
        .padding(24)
        .foregroundStyle(.white)
        .frame(maxWidth: .infinity, maxHeight: .infinity)
    }
}

struct RideView: View {
    let session: StadiumSession
    let readiness: StadiumSceneReadiness
    let onSceneReady: () -> Void

    var body: some View {
        GeometryReader { geometry in
            let size = geometry.size
            ZStack {
                RideSceneView(session: session, readiness: readiness, onSceneReady: onSceneReady)
                JumbotronOnItsScreen(session: session, size: size)
                BubblesOverlay(session: session)
                FingerTouches(session: session)
                InterludeOverlay(session: session, size: size)
            }
            .frame(width: size.width, height: size.height)
        }
    }
}

struct JumbotronOnItsScreen: View {
    let session: StadiumSession
    let size: CGSize

    var body: some View {
        let corners = ScreenCorners.project(Cameras.jumbotronCorners(parameters: session.parameters), camera: session.camera, viewSize: size)
        ScreenFace(corners: corners, size: CGSize(width: 480, height: 270)) {
            JumbotronFace(session: session)
        }
    }
}

struct JumbotronFace: View {
    let session: StadiumSession

    var body: some View {
        let shows = RideRig.jumbotron(session.snapshot, parameters: session.parameters)
        ZStack {
            // Keep hidden programs mounted to preserve their scene state between appearances.
            CrewPicture(session: session).opacity(shows.isCrew ? 1 : 0)
            #if canImport(SpriteKit)
            JumbotronWhaleyView(session: session, shown: shows.isWhaley).opacity(shows.isWhaley ? 1 : 0)
            #endif
            switch shows {
            case .crew, .whaley: EmptyView()
            case .ball, .pitcher, .fan: LivePicture(session: session)
            case .result, .board: InfieldPicture(session: session)
            }
            let overlays = RideRig.overlays(session.snapshot, parameters: session.parameters)
            let badge = overlays.badge ? HomeBadge(skin: session.skin) : nil
            if let result = overlays.result {
                ResultStrip(result: result.result, height: shows.isWhaley ? 48 : 57, skin: session.skin)
            }
            if let badge {
                badge
            }
            if let name = overlays.caption {
                // Beside the badge the caption keeps to the room it leaves on both sides, scaling down rather than covering it.
                let layout = RideRig.BoardLayout.self
                VStack {
                    Text(name).font(.system(size: layout.captionFont, weight: .black, design: .rounded))
                        .foregroundStyle(Color.yellow)
                        .lineLimit(1).minimumScaleFactor(layout.captionMinimumScale)
                        .padding(.horizontal, layout.captionPadding.horizontal).padding(.vertical, layout.captionPadding.vertical)
                        .background(.black.opacity(0.7), in: Capsule())
                        .frame(maxWidth: layout.captionWidth(besideBadge: badge != nil))
                    Spacer()
                }
                .padding(.top, layout.captionTop)
            }
        }
    }
}

struct CrewPicture: View {
    let session: StadiumSession

    var body: some View {
        CrewShotView(session: session)
    }
}

/// The fictional home side's badge in a corner of field coverage; decorative, never a result or request.
struct HomeBadge: View {
    let short: String
    let primary: Paint
    let secondary: Paint
    let foldedTab: Bool

    init?(skin: ResolvedSkin?) {
        guard let look = RideRig.BoardBadge(skin: skin) else { return nil }
        short = look.short
        primary = look.primary
        secondary = look.secondary
        foldedTab = look.foldedTab
    }

    var body: some View {
        VStack {
            HStack(spacing: RideRig.BoardLayout.badgeSpacing) {
                if foldedTab {
                    // One solid device with the short identifier beside it (chapter 17's broadcast badge).
                    ZStack {
                        HomeMarkShape(layer: .back).fill(primary.color)
                        HomeMarkShape(layer: .tab).fill(secondary.color)
                        HomeMarkShape(layer: .stripe).fill(primary.color)
                    }
                    .frame(width: RideRig.BoardLayout.badgeDevice.width, height: RideRig.BoardLayout.badgeDevice.height)
                    .shadow(color: .black.opacity(0.35), radius: 1)
                }
                Text(short)
                    .font(.system(size: RideRig.BoardLayout.badgeFont, weight: .heavy, design: .rounded))
                    .foregroundStyle(secondary.color)
                    .padding(.horizontal, RideRig.BoardLayout.badgePadding.horizontal).padding(.vertical, RideRig.BoardLayout.badgePadding.vertical)
                    .background(primary.color, in: Capsule())
                    .overlay(Capsule().stroke(secondary.color, lineWidth: 2))
                Spacer()
            }
            Spacer()
        }
        .padding(RideRig.BoardLayout.margin)
        .accessibilityHidden(true)
    }
}

/// The home mark (chapter 17), the same outline the FieldConstruction library places on the board header, the clubhouse
/// and the entrance lintels: a squat tab with its upper right corner clipped, a broad stripe, and a return below that
/// slants out to the left. Mark units: the tab spans u -0.5...0.5 and v -0.31...0.31; the return reaches u -0.58 and
/// v -0.45, so the whole mark fills a 1.08 x 0.76 box.
struct HomeMarkShape: Shape {
    enum Layer { case tab, stripe, back }
    var layer: Layer

    func path(in r: CGRect) -> Path {
        let s: CGFloat = min(r.width / 1.08, r.height / 0.76)
        func pt(_ u: CGFloat, _ v: CGFloat) -> CGPoint { CGPoint(x: r.minX + (u + 0.58) * s, y: r.minY + (0.31 - v) * s) }
        var p = Path()
        switch layer {
        case .tab:
            p.move(to: pt(-0.5, -0.31))
            p.addLine(to: pt(0.5, -0.31))
            p.addLine(to: pt(0.5, 0.12))
            p.addLine(to: pt(0.31, 0.31))
            p.addLine(to: pt(-0.5, 0.31))
            p.closeSubpath()
        case .stripe:
            p.move(to: pt(-0.5, -0.06))
            p.addLine(to: pt(0.5, -0.06))
            p.addLine(to: pt(0.5, 0.07))
            p.addLine(to: pt(-0.5, 0.07))
            p.closeSubpath()
        case .back:
            p.move(to: pt(-0.5, -0.31))
            p.addLine(to: pt(0.5, -0.31))
            p.addLine(to: pt(0.42, -0.45))
            p.addLine(to: pt(-0.58, -0.45))
            p.closeSubpath()
        }
        return p
    }
}

struct ResultStrip: View {
    let result: ShotResult
    let height: CGFloat
    var skin: ResolvedSkin? = nil

    var body: some View {
        let mark = RideRig.ResultMark(result)
        // Shape carries the meaning; the package's colours only support it.
        let check = skin?.recipe(.signalCorrect)?.color("mark", Paint(0.2, 0.7, 0.3))
        let cross = skin?.recipe(.signalIncorrect)?.color("mark", Paint(0.86, 0.2, 0.18))
        let colour = mark == .check ? (check?.color ?? Color.green) : (cross?.color ?? Color.red)
        VStack(spacing: 0) {
            Spacer(minLength: 0)
            ZStack {
                colour.opacity(0.85)
                Circle().fill(Color.white)
                    .frame(width: height * 0.8, height: height * 0.8)
                Image(systemName: mark.symbol)
                    .font(.system(size: height * 0.44, weight: .black))
                    .foregroundStyle(colour)
            }
            .frame(maxWidth: .infinity)
            .frame(height: height)
            .accessibilityHidden(true)
        }
    }
}

struct CrewShotView: View {
    let session: StadiumSession

    var body: some View {
        let shot = session.crewShot()
        Canvas { context, size in
            guard let shot else { return }
            ShotDrawing.draw(shot, in: &context, size: size)
        }
    }
}

enum ShotDrawing {
    static func draw(_ shot: RideRig.CrewShot, in context: inout GraphicsContext, size: CGSize) {
        let sx = size.width / CGFloat(RideRig.crewSize.x), sy = size.height / CGFloat(RideRig.crewSize.y)
        func at(_ p: SIMD2<Float>) -> CGPoint { CGPoint(x: CGFloat(p.x) * sx, y: CGFloat(p.y) * sy) }
        context.fill(Path(CGRect(origin: .zero, size: size)), with: .color(shot.backdrop.color))
        for piece in shot.pieces {
            if piece.radius > 0, let c = piece.points.first {
                let r = CGFloat(piece.radius)
                let rect = CGRect(x: at(c).x - r * sx, y: at(c).y - r * sy, width: 2 * r * sx, height: 2 * r * sy)
                if piece.part == .glow {
                    context.fill(Path(ellipseIn: rect), with: .radialGradient(
                        Gradient(colors: [piece.paint.color.opacity(0.75), piece.paint.color.opacity(0)]),
                        center: at(c), startRadius: 0, endRadius: r * sx))
                } else {
                    context.fill(Path(ellipseIn: rect), with: .radialGradient(
                        Gradient(colors: [piece.paint.lit(1.2).color, piece.paint.color, piece.paint.lit(0.75).color]),
                        center: CGPoint(x: rect.minX + rect.width * 0.36, y: rect.minY + rect.height * 0.3),
                        startRadius: 0, endRadius: r * sx * 1.9))
                    context.stroke(Path(ellipseIn: rect), with: .color(piece.paint.lit(0.45).color), lineWidth: 1.5 * sx)
                }
            } else if piece.points.count >= 3 {
                var face = Path()
                face.addLines(piece.points.map(at))
                face.closeSubpath()
                let flat = piece.part.isFlat
                context.fill(face, with: .color(flat ? piece.paint.color : piece.paint.lit(piece.light).color))
                if !flat && piece.part != .trace {
                    context.stroke(face, with: .color(piece.paint.lit(0.45).color), lineWidth: 1.5 * sx * CGFloat(shot.outline))
                }
            }
        }
    }
}

struct LivePicture: View {
    let session: StadiumSession

    var body: some View {
        Canvas { context, size in
            guard let shot = session.liveShot() else { return }
            ShotDrawing.draw(shot, in: &context, size: size)
        }
    }
}

extension Paint {
    var color: Color { Color(red: r, green: g, blue: b) }
}

struct InfieldPicture: View {
    let session: StadiumSession

    var body: some View {
        Canvas { context, size in
            ShotDrawing.draw(RideRig.infieldShot(session.snapshot, context: session.portraitContext), in: &context, size: size)
        }
    }
}

struct TopBar: View {
    /// The menu at the top right (tally, debug levels, appearance, restart, sound and run export) is hidden for now.
    /// Set this to true to bring it back; nothing else depends on it.
    static let showsMenu = false

    let session: StadiumSession

    var body: some View {
        HStack(spacing: 10) {
            RideTempo(session: session)
                .lineLimit(1).minimumScaleFactor(0.6)
            if Self.showsMenu {
                Spacer(minLength: 4)
                menu
            }
        }
        .foregroundStyle(.white)
        .padding(.horizontal, 14)
        .padding(.vertical, 8)
        .background(.black.opacity(0.55), in: Capsule())
        // Without the menu the bar hugs the tempo at the leading edge.
        .frame(maxWidth: .infinity, alignment: .leading)
    }

    private var menu: some View {
        Menu {
            RideTallySection(session: session)
            DebugSection(session: session)
            Section("Appearance") {
                // The active package stays for this ride; a choice here waits for the next new game.
                Picker(selection: Binding(get: { session.pendingSkin }, set: { session.chooseSkin($0) })) {
                    ForEach(SkinLibrary.ids, id: \.self) { id in
                        Text(LocalizedStringKey(SkinLibrary.displayName(id))).tag(id)
                    }
                } label: {
                    Label("Appearance for the next game", systemImage: "paintpalette")
                }
                Text("Now showing \(SkinLibrary.displayName(session.skin?.id ?? SkinLibrary.defaultID))")
            }
            Section {
                Button("Play again", systemImage: "arrow.counterclockwise") { session.playAgain() }
                Picker(selection: Binding(get: { session.audioOutput }, set: { session.audioOutput = $0 })) {
                    ForEach(AudioOutput.allCases) { Text($0.rawValue).tag($0) }
                } label: {
                    Label("Sound", systemImage: "speaker.wave.2")
                }
                Button("Save run", systemImage: "square.and.arrow.down") {
                    _ = session.saveRecording()
                }
            }
        } label: {
            MenuLabel(session: session)
        }
    }
}

struct RideTempo: View {
    let session: StadiumSession

    var body: some View {
        let s = session.snapshot
        let bpm = Int(s.ride.tempo.double.rounded())
        HStack(spacing: 6) {
            Circle().fill(Color.yellow.opacity(0.25 + 0.75 * RideRig.beatGlow(s))).frame(width: 9, height: 9)
            Text("\(bpm) bpm").font(.subheadline.weight(.bold))
        }
        .accessibilityElement(children: .ignore)
        .accessibilityLabel("\(bpm) beats a minute")
    }
}

struct MenuLabel: View {
    let session: StadiumSession

    var body: some View {
        Image(systemName: "ellipsis.circle").font(.title3)
            .foregroundStyle(session.repeatState == .off ? Color.white : Color.yellow)
            .accessibilityLabel(session.repeatState == .off ? "Menu" : "Menu, debug: \(RideRig.debugTitle(session.repeatState))")
    }
}

// Read the cached tally instead of the snapshot to avoid redrawing the menu every tick.
struct RideTallySection: View {
    let session: StadiumSession

    var body: some View {
        Section("WhaleKart") {
            ForEach(session.menuTally) { line in
                Label(line.text, systemImage: line.symbol)
            }
        }
    }
}

struct DebugSection: View {
    let session: StadiumSession

    var body: some View {
        Section("Debug") {
            Picker(selection: Binding(get: { session.repeatState }, set: { session.setRepeat($0) })) {
                ForEach(RepeatState.allCases, id: \.self) { state in
                    Text(RideRig.debugTitle(state)).tag(state)
                }
            } label: {
                Label("Level", systemImage: "ladybug")
            }
            .pickerStyle(.inline)
            Toggle(isOn: Binding(get: { session.parked }, set: { session.setParked($0) })) {
                Label("Static", systemImage: "pause.circle")
            }
            .disabled(session.repeatState == .off)
        }
    }
}
#endif
