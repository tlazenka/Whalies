package whaley.core

import whaley.cocos.*

class GameHostSuite extends munit.FunSuite:
  /** Notes what it is asked to do with the music and the effects without a source, and how many sources there are. */
  private final class Heard extends SoundPlayer:
    private val notes = new StringBuilder
    var sources: Int = 0
    var knocks: Int = 0

    /** What there was since the last time. */
    def take(): String =
      val taken = notes.toString
      notes.clear()
      taken
    private def note(what: String): Unit = notes.append(s"$what. ")

    override def newSource(source: Int, sound: Sound): Unit = sources += 1
    override def setGain(source: Int, gain: Float): Unit = ()
    override def play(source: Int): Unit = knocks += 1
    override def playIfIdle(source: Int): Unit = ()
    override def stop(source: Int): Unit = ()
    override def free(source: Int): Unit = sources -= 1
    override def playEffect(sound: Sound): Unit = note(s"effect ${sound.file}")
    override def startMusic(track: Sound): Unit = note(s"music ${track.file}")
    override def setMusicPlaying(playing: Boolean): Unit = note(if playing then "music on" else "music off")
    override def setSuspended(suspended: Boolean): Unit = note(if suspended then "silence" else "sound")
    override def freeAll(): Unit = sources = 0

  private val FirstPicture = Point(71.0, 195.0)

  private def atMenu(storage: GameStorage = MemoryStorage(), sound: SoundPlayer = Silence): GameHost =
    val host = GameHost(sound, storage)
    pass(host, 15) // The title has come up.
    host
  private def inLevel(number: Int, sound: SoundPlayer = Silence): GameHost = GameHost(sound, MemoryStorage(), Some(number))

  private def pass(host: GameHost, refreshes: Int): Unit = for _ <- 0 until refreshes do host.advance(1.0 / 60.0)
  private def tap(host: GameHost, at: Point): Unit =
    host.pointerDown(at)
    host.pointerUp()
  private def framesOf(host: GameHost): Int = host.game.director.frameCount
  private def levelOf(host: GameHost): GameLayer = host.game.levelsOnScreen(0)

  // ---- time ----

  test("every sixtieth of a second is one refresh, on displays of any rate"):
    val host = inLevel(1)
    val start = framesOf(host)
    pass(host, 60)
    assertEquals(framesOf(host) - start, 60)
    // Clocks that count milliseconds
    for i <- 0 until 60 do host.advance(if i % 3 == 0 then 0.016 else 0.017)
    assertEquals(framesOf(host) - start, 120)
    for _ <- 0 until 144 do host.advance(1.0 / 144.0)
    assert(math.abs(framesOf(host) - start - 180) <= 1, "144 Hz")
    val before = framesOf(host)
    host.advance(10.0)
    assertEquals(framesOf(host) - before, 15, "time that was slept through is not made up for")
    host.advance(-1.0)
    assertEquals(framesOf(host) - before, 15)

  test("a frame is to be painted once"):
    val host = GameHost(Silence, MemoryStorage())
    assert(host.isDue, "the first frame is there at once")
    assert(host.draws().items.nonEmpty)
    assert(!host.isDue)
    pass(host, 1)
    assert(host.isDue)

  // ---- music ----

  test("the menu has music, a level has none"):
    val heard = Heard()
    val host = atMenu(sound = heard)
    assertEquals(heard.take(), "music A.mp3. music on. ")
    tap(host, Point(50.0, 90.0))
    assertEquals(heard.knocks, 1)
    tap(host, FirstPicture)
    pass(host, 45)
    assert(host.isInLevel)
    assertEquals(heard.take(), "music off. ")
    host.togglePause()
    assertEquals(heard.take(), "effect pause01.wav. ")
    host.quitLevel()
    pass(host, 60)
    assert(!host.isInLevel)
    assertEquals(heard.take(), "music on. ")
    assertEquals(heard.sources, 1, "the sources of the level are gone, and the menu has its own")

  test("a game that starts in a level begins the music when it comes to the menu"):
    val heard = Heard()
    val host = inLevel(1, heard)
    pass(host, 10)
    heard.take()
    host.quitLevel()
    pass(host, 60)
    assert(heard.take().endsWith("music A.mp3. "))

  // ---- what is kept ----

  test("the game is saved by the menu and when it is left, and taken up again"):
    val storage = MemoryStorage()
    val host = atMenu(storage)
    assertEquals(storage.loadGame(), None)
    // The bubble of the extra bounce
    tap(host, Point(141.0, 64.0))
    def saved: GameState = storage.loadGame().flatMap(text => SavedGame.read(text)).get
    assert(!saved.hasExtraBounce)
    host.openLevel(3)
    pass(host, 40)
    host.setHidden(true)
    assert(saved.levels(2).totalTime > 0.5, "the time in the level")
    val next = atMenu(storage)
    assert(!next.game.state.hasExtraBounce)
    assertEquals(next.game.state.levels(2).totalTime, saved.levels(2).totalTime)

  test("progress from before this port had the original's saved game is taken over once"):
    val storage = MemoryStorage(oldProgress = Some("whaley-progress|1\n3|true|true"))
    val host = atMenu(storage)
    assertEquals(host.game.state.levelsAchieved, 3)
    assert(host.isInvincible)
    host.toggleInvincibility()
    host.openLevel(1)
    assert(!host.isInvincible, "the star is remembered across games")
    assert(storage.loadGame().nonEmpty)
    assert(!atMenu(storage).isInvincible, "and is not taken from the old progress again")

  // ---- the window ----

  test("no time passes for a window that is not active or not seen"):
    val host = inLevel(1)
    pass(host, 30)
    val whale = levelOf(host).whale
    host.setActive(false)
    pass(host, 60)
    assert(host.isPaused)
    assertEquals(levelOf(host).whale, whale)
    host.setHidden(true)
    val left = framesOf(host)
    pass(host, 60)
    assertEquals(framesOf(host), left)
    host.setHidden(false)
    host.setActive(true)
    assert(!host.isPaused)
    pass(host, 3)
    assert(levelOf(host).whale != whale, "it goes on")

  test("platforms may tell in any order what becomes of the window, and twice"):
    val tally = Tally()
    val heard = Heard()
    val host = GameHost(heard, MemoryStorage(), Some(1), tally)
    heard.take()
    host.setActive(true)
    host.setActive(false)
    host.setActive(false)
    assertEquals(heard.take(), "silence. ")
    host.setHidden(true)
    host.setHidden(true)
    host.setHidden(false)
    assert(host.isPaused, "seen, but without the focus")
    host.setHidden(true)
    host.setActive(true)
    host.setActive(false)
    host.setActive(true)
    assertEquals(heard.take(), "", "a window that is not seen makes no sound")
    host.setHidden(false)
    assertEquals(heard.take(), "sound. ")
    assert(!host.isPaused, "the focus came first")
    host.setHidden(true)
    assertEquals(heard.take(), "silence. ")
    host.setHidden(false)
    host.setActive(true)
    assertEquals(heard.take(), "sound. ")
    assertEquals(Machines.Window.ways.filter(way => tally.count(way) == 0), Vector(), "ways that this test does not take")

  test("a press on the game makes its window the active one"):
    val host = atMenu()
    host.setActive(false)
    tap(host, FirstPicture)
    pass(host, 45)
    assert(host.isInLevel)

  test("a finger that the system takes away has not tapped"):
    val host = atMenu()
    host.pointerDown(FirstPicture)
    host.setActive(false)
    host.setActive(true)
    host.pointerUp()
    pass(host, 60)
    assert(!host.isInLevel)

  // ---- keys ----

  test("keys do what a finger can do on the bar and the menu"):
    val host = atMenu()
    host.togglePause()
    host.quitLevel()
    assert(!host.isInLevel, "in the menu there is nothing to pause or quit")
    host.openLatestLevel()
    pass(host, 45)
    assertEquals(levelOf(host).level.number, 1)
    host.togglePause()
    assert(host.isPaused)
    host.togglePause()
    assert(!host.isPaused)
    host.togglePause()
    host.quitLevel()
    pass(host, 60)
    assert(!host.isInLevel)
    assertEquals(host.game.state.levels(0).checkpoint, None)

  test("the latest level opens although a painting is open"):
    val host = atMenu()
    host.pointerDown(FirstPicture)
    pass(host, 70)
    host.pointerUp()
    host.openLatestLevel()
    pass(host, 45)
    assert(host.isInLevel)

  test("a level can be opened, started anew and followed by the next"):
    val host = atMenu()
    host.openLevel(5)
    pass(host, 5)
    assertEquals(levelOf(host).level.number, 5)
    assertEquals(host.sceneName, "THE SCAPEGOAT")
    host.openNextLevel()
    assertEquals(levelOf(host).level.number, 6)
    host.openNextLevel()
    assertEquals(levelOf(host).level.number, 1)
    val levels = host.game.state.levels
    levels(0).captured += 0
    levels(0).checkpoint = Some(0)
    levels(3).captured += 1
    host.restartLevel()
    val state = host.game.state
    assert(state.levels(0).captured.isEmpty)
    assertEquals(state.levels(3).captured.length, 1, "the other levels are left alone")
    assertEquals(state.levelsAchieved, 1, "to look at a level is not to have reached it")

  // ---- what is drawn ----

  test("every game is looked at anew"):
    // Level 1 has more flames than level 3, and both are scene 1 of their games.
    val host = inLevel(1)
    pass(host, 5)
    host.draws()
    host.setMotionReduced(true)
    for level <- Vector(2, 3) do
      host.openLevel(level)
      pass(host, 5)
      val flames = Drawn.everything(host.draws()).count:
        case Draw.Image(patch, _, _, _, _, _) => Drawn.isFlame(patch)
        case _ => false
      assertEquals(flames, levelOf(host).flames.length)

  test("the original look has the original images"):
    val host = inLevel(1)
    def newest: Int = Drawn.everything(host.draws()).collect { case Draw.Image(_, texture, _, _, _, _) => texture }.max
    assert(newest >= GameData.textures.length)
    host.hasOriginalLook = true
    assert(newest < GameData.textures.length)

  test("a finished game has another title"):
    val host = atMenu(MemoryStorage(oldProgress = Some("whaley-progress|1\n7|false|false")))
    assertEquals(host.title, "Glad Whale")
    assertEquals(host.sceneName, "Glad Whale")
    assertEquals(atMenu().title, "Gray Whale")

  test("a window's points are the game's"):
    val phone = Size(320.0, 568.0)
    val wide = Viewport(Size(1136.0, 568.0), phone)
    assertEquals(wide.scale, 1.0)
    assertEquals(wide.toGame(Point(408.0, 10.0)), Point(0.0, 10.0))
    val tall = Viewport(Size(640.0, 2000.0), phone)
    assertEquals(tall.toGame(Point(320.0, 432.0 + 100.0)), Point(160.0, 50.0))
    assert(tall.isInside(Point(0.0, 0.0)))
    assert(!tall.isInside(Point(320.0, 0.0)))
    assert(!tall.isInside(Point(10.0, -0.5)))
