package whaley.core

import whaley.cocos.*

/** What the original did not have, which no recording can check: the counterpart of the C core's tests/extras.c. */
class ExtrasSuite extends munit.FunSuite:
  /** What there is to see of a game, counted frame by frame. */
  private final case class Seen(frames: Int = 0, deaths: Int = 0, flames: Int = 0, turnedFlames: Int = 0, water: Int = 0)

  /** Plays the touches of a recorded game in which the whale dies in a flame. */
  private def play(isInvincible: Boolean = false, isMotionReduced: Boolean = false): Seen =
    val app = WhaleyApp(WhaleyConfig(entry = Entry.InLevel(1, GameMode.ExtraBounce)))
    app.isInvincible = isInvincible
    val look = Look()
    look.isMotionReduced = isMotionReduced
    look.watch(app)
    val trace = Recordings.named("level1-death-restart").trace
    assert(trace.contains("M entry level 1 1"))
    var seen = Seen()
    for line <- trace.linesIterator if line.startsWith("V ") || line.startsWith("I ") do
      line.split(" ").toVector match
        case Vector("V", _, timestamp) =>
          val drew = app.refresh(timestamp.toDouble)
          look.watch(app)
          if drew then seen = seeMore(seen, app, look)
        case Vector("I", "b", x, y) => app.touchBegan(Point(x.toDouble, y.toDouble))
        case Vector("I", "m", x, y) => app.touchMoved(Point(x.toDouble, y.toDouble))
        case _ => app.touchEnded()
    seen

  private def seeMore(seen: Seen, app: WhaleyApp, look: Look): Seen =
    val draws = Drawn.everything(look.draws(app))
    val flames = draws.collect { case Draw.Image(patch, _, _, _, _, _) if Drawn.isFlame(patch) => patch }
    // Drops and puddles: the only plain rectangles of a level that are smaller than its bar.
    val water = draws.collect { case Draw.Fill(patch) if patch.group != 0 && patch.height < 20.0f => patch }
    Seen(
      frames = seen.frames + 1,
      deaths = seen.deaths + (if app.levelsOnScreen(0).stage.isDead then 1 else 0),
      flames = seen.flames + flames.length,
      turnedFlames = seen.turnedFlames + flames.count(flame => flame.transform.b != 0.0),
      water = seen.water + water.length)

  test("invincible, the whale does not die of what killed it"):
    assert(play().deaths > 0)
    assertEquals(play(isInvincible = true).deaths, 0)

  test("with reduced motion the flames stand still, nothing trails from the whale, and the game is the same"):
    val moving = play()
    val still = play(isMotionReduced = true)
    assert(moving.turnedFlames > 0)
    assert(moving.water > 0)
    assert(still.flames > 0)
    assertEquals(still, moving.copy(turnedFlames = 0, water = 0))

  test("four levels have other paintings and names than in 2010"):
    def name(level: Int, names: Vector[String]): String = WhaleyApp(WhaleyConfig(levelNames = names)).levelName(level)
    assertEquals(name(1, LevelNames.Of2010), "DRYDOCK AT LIVERPOOL")
    assertEquals(name(1, LevelNames.Today), "AN AFRICAN SETTING")
    assertEquals(name(2, LevelNames.Of2010), "LIFE LINE")
    assertEquals(name(2, LevelNames.Today), "THE CREATION")
    assertEquals(WhaleyApp(WhaleyConfig()).levelName(5), "THE SCAPEGOAT")

/** For looking at a frame. */
object Drawn:
  /** Everything on it, also in a scene that is cut into tiles. */
  def everything(list: DrawList): Vector[Draw] = open(list.items)
  private def open(draws: Vector[Draw]): Vector[Draw] = draws.flatMap:
    case Draw.Cut(_, scene, _) => open(scene)
    case draw => Vector(draw)

  def isFlame(patch: Patch): Boolean = patch.role match
    case Some(Part.Flame(_)) => true
    case _ => false
