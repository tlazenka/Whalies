// Revision 2: the fit survey in Records/Field/survey.json has the measurements that the Field package was fitted to.
// These checks tie it to the live accepted parameters so the two cannot drift apart.

import Foundation
import Testing
import StadiumCore
import WhaleKartCore
import CrowdCore
import StadiumGame
@testable import StadiumKit

private func survey() throws -> [String: Any] {
    let stadium = URL(fileURLWithPath: #filePath).deletingLastPathComponent().deletingLastPathComponent().deletingLastPathComponent()
    let data = try Data(contentsOf: stadium.appendingPathComponent("Records/Field/survey.json"))
    return try #require(try JSONSerialization.jsonObject(with: data) as? [String: Any])
}

private func object(_ v: Any?) -> [String: Any] { v as? [String: Any] ?? [:] }
private func list(_ v: Any?) -> [Any] { v as? [Any] ?? [] }

private func number(_ v: Any?) -> Double? {
    if let d = v as? Double { return d }
    if let i = v as? Int { return Double(i) }
    if let n = v as? NSNumber { return n.doubleValue }
    return nil
}

private func numbers(_ v: Any?) -> [Double] { list(v).compactMap { number($0) } }

private func close(_ a: Double?, _ b: Double, _ tolerance: Double = 1e-3) -> Bool {
    guard let a else { return false }
    return abs(a - b) <= tolerance
}

@Test
func theSurveyMatchesTheAcceptedBowlRouteAndBoard() throws {
    let s = try survey()
    let p = StadiumParameters.stadium
    let bowl = object(s["bowl"])
    let rows = list(bowl["rows"]).map { object($0) }
    #expect(rows.count == p.stands.rows.count)
    for (row, accepted) in zip(rows, p.stands.rows) {
        #expect(close(number(row["radius"]), accepted.radius.double) && close(number(row["floor"]), accepted.base.double))
        #expect(close(number(row["head"]), accepted.base.double + p.stands.headHeight.double))
    }
    #expect(number(bowl["seatsPerRow"]) == Double(p.stands.seats))
    #expect(close(number(bowl["startTurns"]), p.stands.start.double, 1e-6))
    #expect(numbers(bowl["aisleAfterSeats"]) == Array(stride(from: VenueLayout.aisleEvery / 2 - 1, to: p.stands.seats, by: VenueLayout.aisleEvery)).map(Double.init))
    #expect(close(number(bowl["aisleHalfWidth"]), Double(VenueLayout.aisleHalfWidth)) && close(number(bowl["bayClear"]), Double(VenueLayout.bayClear)))
    #expect(numbers(bowl["accessibleSeats"]) == CrowdCast.accessibleSeats.map(Double.init))
    let garden = object(bowl["garden"])
    #expect(number(garden["firstSeat"]) == Double(p.ride.garden.firstSeat) && number(garden["seats"]) == Double(p.ride.garden.seats))

    let route = object(s["route"])
    #expect(close(number(route["ringRadius"]), p.ride.ringRadius.double) && close(number(route["railHalf"]), p.ride.railHalf.double))
    #expect(close(number(route["roadHalf"]), KartParameters.stadium.roadHalf.double))

    let board = object(s["board"])
    #expect(numbers(board["centre"]) == [p.jumbotron.x.double, p.jumbotron.y.double, p.jumbotron.z.double])
    #expect(close(number(board["width"]), p.jumbotronWidth.double) && close(number(board["height"]), p.jumbotronHeight.double))
    #expect(close(number(board["facingTurns"]), Cameras.jumbotronHeading(parameters: p), 1e-5))
    let surveyed = list(object(board["corners"])["stadium"]).map { numbers($0) }
    let accepted = Cameras.jumbotronCorners(parameters: p).map { SceneMapping.stadium($0) }
    #expect(surveyed.count == 4 && accepted.count == 4)
    for (a, b) in zip(surveyed, accepted) {
        #expect(a.count == 3 && close(a[0], b.x, 0.01) && close(a[1], b.y, 0.01) && close(a[2], b.z, 0.01), "corner \(a)")
    }
}

@Test
func theSurveyMatchesTheAcceptedCarCameraAndPeople() throws {
    let s = try survey()
    let p = StadiumParameters.stadium
    let car = object(s["car"])
    let wheels = object(car["wheels"])
    let h = p.ride.bullpenCart
    #expect(close(number(wheels["back"]), h.wheelBack.double) && close(number(wheels["front"]), h.wheelFront.double))
    #expect(close(number(wheels["side"]), h.wheelSide.double) && close(number(wheels["radius"]), h.wheelRadius.double))
    #expect(close(number(wheels["centreHeight"]), h.wheelHeight.double))
    let outlets = object(car["outlets"])
    #expect(close(number(outlets["side"]), h.pipeSide.double) && close(number(outlets["aft"]), h.pipeBack.double))
    #expect(close(number(outlets["height"]), h.pipeHeight.double))
    let hop = object(car["hop"])
    #expect(number(hop["ticks"]) == Double(p.ride.hop.ticks))
    #expect(close(number(hop["lift"]), Double(RideRig.hopLift(p.ride.hop.ticks / 2, ticks: p.ride.hop.ticks))))
    let turret = object(car["turret"])
    #expect(close(number(turret["height"]), p.muzzleHeight.double - 0.15))
    #expect(close(number(object(car["driver"])["flameRadius"]), Double(FlameMascot.radius)))

    let camera = object(s["camera"])
    let v = p.ride.view
    #expect(close(number(camera["behind"]), v.behind.double) && close(number(camera["up"]), v.up.double))
    #expect(close(number(camera["tanHalfV"]), v.tanHalfV.double, 1e-4))
    // The core counts angles in 65,536ths of a turn, so it can miss the surveyed degrees by half of one.
    let halfStep = 180.0 / 65536
    #expect(close(number(camera["yawOffsetDegrees"]), v.yawOffset.double * 360, halfStep))
    #expect(close(number(camera["pitchBelowDegrees"]), v.pitchBelow.double * 360, halfStep))
    #expect(numbers(camera["picture"]) == [p.picture.width.double, p.picture.height.double])

    let fielders = object(s["fielders"])
    let keys = ["catcher", "batter", "umpire", "first", "second", "short", "third", "left", "centre", "right"]
    for (key, f) in zip(keys, Fielder.all) {
        let xz = numbers(fielders[key])
        #expect(xz.count == 2 && close(xz[0], f.x.double) && close(xz[1], f.z.double), "\(key)")
    }

    // A, the standing adult study height, from the Field adult build.
    let skin = try SkinLibrary.stage("field").get()
    let adults = skin.people[.spectatorAdult] ?? []
    let adult = try #require(adults.first { $0.id.contains("adult-cap") } ?? adults.first)
    let build = adult.figure.build
    #expect(close(number(object(s["people"])["A"]), Double(build.standingHeads * build.head), 0.002))
}
