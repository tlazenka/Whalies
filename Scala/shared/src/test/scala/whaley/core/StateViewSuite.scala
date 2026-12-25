package whaley.core

class StateViewSuite extends munit.FunSuite:
  private def pass(host: GameHost, refreshes: Int): Unit = for _ <- 0 until refreshes do host.advance(1.0 / 60.0)

  test("a level says what everything in it is doing"):
    val view = StateView()
    val host = GameHost(Silence, MemoryStorage(), Some(4), view)
    pass(host, 5)
    val lines = StateView.describe(host.game)
    assertEquals(lines(0), "Level 4: Playing")
    assertEquals(lines(1), "Finger: Up")
    assert(lines(2).startsWith("Whale: "), lines(2))
    assertEquals(lines(3), "Bubbles: 3 Resting")
    assert(lines(4).startsWith("Flames: 40 Burning, "), lines(4))
    host.obey(Command.TogglePause)
    assertEquals(StateView.describe(host.game)(0), "Level 4: Paused")

  test("a step is told once, with how many things have taken it"):
    val view = StateView()
    val host = GameHost(Silence, MemoryStorage(), Some(4), view)
    val first = host.game.levelsOnScreen(0).flames.count(flame => flame.burns == Burns.Odd)
    assertEquals(view.news(), Vector(s"Fire: Out --TurnBegan--> Kindling, $first times"))
    assertEquals(view.news(), Vector())
    host.obey(Command.TogglePause)
    host.obey(Command.TogglePause)
    assertEquals(view.news(), Vector("Stage: Playing --BarTouched--> Paused", "Stage: Paused --ContinueTouched--> Playing"))

  test("the menu is on view while the level goes"):
    val host = GameHost(Silence, MemoryStorage(), Some(4))
    host.obey(Command.Quit)
    pass(host, 5)
    val lines = StateView.describe(host.game)
    assertEquals(lines(0), "Menu: Idle")
    assertEquals(lines(1), "Level 4: Quit")
