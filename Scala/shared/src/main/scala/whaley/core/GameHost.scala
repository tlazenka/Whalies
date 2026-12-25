package whaley.core

import whaley.cocos.*
import whaley.machine.{Journal, Machine}

/** The sounds of a platform. A source is one voice, which plays one sound at a time; Event explains the rest. */
trait SoundPlayer:
  def newSource(source: Int, sound: Sound): Unit
  def setGain(source: Int, gain: Float): Unit
  /** From the beginning, whatever it is doing. */
  def play(source: Int): Unit
  def playIfIdle(source: Int): Unit
  def stop(source: Int): Unit
  def free(source: Int): Unit
  /** Without a source. */
  def playEffect(sound: Sound): Unit
  /** From the beginning, once. */
  def startMusic(track: Sound): Unit
  /** Pauses the track, or goes on with it; one that has run out starts over. */
  def setMusicPlaying(playing: Boolean): Unit
  /** Nothing sounds while the app is not the active one. */
  def setSuspended(suspended: Boolean): Unit
  /** Another game begins: every source is gone. */
  def freeAll(): Unit

/** Where a platform keeps things. */
trait GameStorage:
  def loadGame(): Option[String]
  def saveGame(text: String): Unit
  /** What the port kept before it had the original's saved game; see OldProgress. */
  def loadOldProgress(): Option[String]
  def loadInvincible(): Boolean
  def saveInvincible(value: Boolean): Unit

/** The screen of the game, as large as fits into a window and centred there. */
final case class Viewport(window: Size, game: Size):
  val scale: Double = math.min(window.width / game.width, window.height / game.height)
  val left: Double = (window.width - game.width * scale) / 2.0
  val top: Double = (window.height - game.height * scale) / 2.0

  /** A point of the window in points of the game's screen, from its top left. */
  def toGame(at: Point): Point = Point((at.x - left) / scale, (at.y - top) / scale)
  def isInside(p: Point): Boolean = p.x >= 0.0 && p.y >= 0.0 && p.x < game.width && p.y < game.height

/** What has become of the window. One without the focus is a phone with a call coming in, and one that cannot be seen an app in the
  * background, whose game is saved.
  */
enum WindowState:
  case Active, Inactive, Hidden
  /** It has the focus and will be seen in a moment: not every platform tells the two in the same order. */
  case Waking

  def isHidden: Boolean = this == Hidden || this == Waking

enum WindowEvent:
  case GotFocus, LostFocus
  /** It is minimized, covered by another tab, or closing. */
  case Hid
  case Shown

object WindowMachine extends Machine[WindowState, WindowEvent]:
  import WindowState.*, WindowEvent.*

  override val name: String = "Window"

  override val table: PartialFunction[(WindowState, WindowEvent), WindowState] =
    case (Active, LostFocus) => Inactive
    case (Inactive, GotFocus) => Active
    case (Inactive, Hid) => Hidden
    case (Hidden, Shown) => Inactive
    case (Hidden, GotFocus) => Waking
    case (Waking, LostFocus) => Hidden
    case (Waking, Shown) => Active

/** What a key can ask for. The first three are taps, and the others something that a finger cannot do. */
enum Command:
  /** The bar at the top of a level, or CONTINUE. */
  case TogglePause
  case Quit
  /** The picture of the last level that the player has reached. */
  case OpenLatest
  case StartOver
  case OpenNext
  case Open(level: Int)
  case ToggleInvincibility

/** What the browser and the desktop app have in common: they hand on time, the pointer, a few keys and what becomes of their
  * window, and paint `draws`.
  */
final class GameHost(sound: SoundPlayer, storage: GameStorage, firstLevel: Option[Int] = None, journal: Journal = Journal.Blank):
  private var app = launch(firstLevel, savedGame())
  private var look = Look()
  private var refreshes = 0
  private var timeBank = 0.0
  private var window: WindowState = WindowState.Active
  private var isFingerDown = false
  private var hasMusic = false
  private var hasNewPicture = true

  /** What the original drew, instead of today's pictures. */
  var hasOriginalLook: Boolean = false

  begin()

  def game: WhaleyApp = app

  // ---- starting ----

  private def savedGame(): String =
    storage.loadGame().orElse(savedByOldPort()).getOrElse("")

  private def savedByOldPort(): Option[String] =
    for old <- storage.loadOldProgress().flatMap(text => OldProgress.read(text)) yield
      storage.saveInvincible(old.isInvincible)
      old.savedGame

  private def launch(level: Option[Int], saved: String): WhaleyApp =
    // A level is begun as the menu would begin it.
    val mode = SavedGame.read(saved).fold(GameMode.ExtraBounce)(state => state.gameMode)
    val entry = level.fold(Entry.AtMenu)(number => Entry.InLevel(number, mode))
    WhaleyApp(WhaleyConfig(entry = entry, savedGame = saved, journal = journal))

  private def begin(): Unit =
    app.isInvincible = storage.loadInvincible()
    // It knows the levels on screen, and those are others now.
    val isMotionReduced = look.isMotionReduced
    look = Look()
    look.isMotionReduced = isMotionReduced
    refreshes = 0
    timeBank = 0.0
    hasNewPicture = true
    look.watch(app)
    carryOut()

  // ---- time ----

  /** Time has passed on the display. */
  def advance(seconds: Double): Unit =
    if !window.isHidden then
      // A display that is meant to refresh 60 times a second is taken at its word.
      val isUsual = math.abs(seconds - GameHost.Refresh) < 0.1 * GameHost.Refresh
      timeBank += (if isUsual then GameHost.Refresh else math.max(0.0, math.min(0.25, seconds)))
      while timeBank > 0.999 * GameHost.Refresh do
        timeBank -= GameHost.Refresh
        refreshes += 1
        if app.refresh(refreshes * WhaleyApp.FrameTime) then hasNewPicture = true
        look.watch(app)
      carryOut()

  /** Whether the game has drawn since it was last painted. */
  def isDue: Boolean = hasNewPicture
  /** The last frame. Its images are Look.images. */
  def draws(): DrawList =
    hasNewPicture = false
    if hasOriginalLook then app.draws else look.draws(app)
  def setMotionReduced(reduced: Boolean): Unit = look.isMotionReduced = reduced

  private def carryOut(): Unit =
    val events = app.takeEvents()
    events.foreach(event => carryOut(event))
    if events.contains(Event.Save) then app.savedGame.foreach(text => storage.saveGame(text))

  private def carryOut(event: Event): Unit = event match
    case Event.SourceNew(source, kind) => sound.newSource(source, kind)
    case Event.SourceGain(source, gain) => sound.setGain(source, gain)
    case Event.SourcePlay(source) => sound.play(source)
    case Event.SourcePlayIfIdle(source) => sound.playIfIdle(source)
    case Event.SourceStop(source) => sound.stop(source)
    case Event.SourceFree(source) => sound.free(source)
    case Event.Effect(kind) => sound.playEffect(kind)
    case Event.MusicPlay(track) => startMusic(track)
    case Event.MusicPause => sound.setMusicPlaying(false)
    case Event.MusicResume if hasMusic => sound.setMusicPlaying(true)
    // A game that was started in a level comes to the menu without music.
    case Event.MusicResume => startMusic(if app.state.isFinished then Sound.GladMusic else Sound.GrayMusic)
    case Event.Save => () // once for all of them

  private def startMusic(track: Sound): Unit =
    hasMusic = true
    sound.startMusic(track)

  // ---- the pointer as a finger, in points of the game's screen ----

  def pointerDown(at: Point): Unit =
    setActive(true)
    if !isFingerDown && window == WindowState.Active then
      isFingerDown = true
      app.touchBegan(at)
      carryOut()
  def pointerMoved(at: Point): Unit =
    if isFingerDown then
      app.touchMoved(at)
      carryOut()
  def pointerUp(): Unit =
    if isFingerDown then
      isFingerDown = false
      app.touchEnded()
      carryOut()
  /** The system took it away. */
  def pointerCancelled(): Unit =
    if isFingerDown then
      isFingerDown = false
      app.touchCancelled()
      carryOut()

  // ---- the window ----

  def setActive(active: Boolean): Unit = tell(if active then WindowEvent.GotFocus else WindowEvent.LostFocus)

  def setHidden(hidden: Boolean): Unit =
    if hidden then
      setActive(false)
      tell(WindowEvent.Hid)
    else tell(WindowEvent.Shown)

  /** Platforms may say the same thing twice. */
  private def tell(event: WindowEvent): Unit =
    if WindowMachine.allows(window, event) then
      val before = window
      window = journal.next(WindowMachine, before, event)
      timeBank = 0.0
      // In the order in which iOS tells an app.
      if before == WindowState.Active then
        pointerCancelled()
        app.willResignActive()
        sound.setSuspended(true)
      if window.isHidden && !before.isHidden then app.didEnterBackground()
      if before.isHidden && !window.isHidden then app.willEnterForeground()
      if window == WindowState.Active then
        app.didBecomeActive()
        sound.setSuspended(false)
      carryOut()

  // ---- keys ----

  /** Whether the command means anything just now. */
  def obey(command: Command): Boolean =
    val isMeant = command match
      case Command.TogglePause | Command.Quit | Command.StartOver | Command.OpenNext => isInLevel
      case Command.OpenLatest => !isInLevel
      case Command.Open(_) | Command.ToggleInvincibility => true
    if isMeant then
      command match
        case Command.TogglePause => togglePause()
        case Command.Quit => quitLevel()
        case Command.OpenLatest => openLatestLevel()
        case Command.StartOver => restartLevel()
        case Command.OpenNext => openNextLevel()
        case Command.Open(level) => openLevel(level)
        case Command.ToggleInvincibility => toggleInvincibility()
    isMeant

  private def tap(at: Point): Unit =
    pointerCancelled()
    pointerDown(at)
    pointerUp()

  /** The level being played or paused, unless the scenes are changing. */
  private def levelInPlay: Option[GameLayer] = app.levelsOnScreen match
    case Vector(level) if app.director.touches.isEnabled && (level.stage == Stage.Playing || level.stage == Stage.Paused) => Some(level)
    case _ => None

  /** On the bar: pause, or CONTINUE. */
  def togglePause(): Unit = levelInPlay.foreach(_ => tap(GameHost.OnBar))

  /** On the bar, if the game is not paused yet, and on QUIT. */
  def quitLevel(): Unit =
    for level <- levelInPlay do
      if level.stage == Stage.Playing then tap(GameHost.OnBar)
      tap(GameHost.OnQuit)

  /** On the picture of the last level the player has reached. */
  def openLatestLevel(): Unit = app.director.scene match
    case menu: MainMenu =>
      val picture = Helpers.bounds(menu.pictures(math.min(GameState.NumLevels, app.state.levelsAchieved) - 1))
      val at = Point(picture.x + picture.width / 2.0, app.director.winSize.height - (picture.y + picture.height / 2.0))
      menu.gesture match
        case Gesture.Looking(_) => tap(at) // closes the painting
        case _ => ()
      tap(at)
    case _ => ()

  /** Not something a finger can do: straight into a level, from its last coin, whether or not it has been reached. */
  def openLevel(number: Int): Unit =
    pointerCancelled()
    app.save()
    carryOut()
    sound.freeAll()
    app = launch(Some(number), app.savedGame.getOrElse(""))
    if window != WindowState.Active then app.willResignActive()
    begin()

  /** The last of the levels on screen: the one that goes while another comes. */
  private def level: Option[Level] = app.levelsOnScreen.lastOption.map(game => game.level)

  /** Nor this: the level from its start, without its coins. */
  def restartLevel(): Unit =
    for level <- level do
      level.forgetProgress()
      openLevel(level.number)

  def openNextLevel(): Unit = level.foreach(level => openLevel(level.number % GameState.NumLevels + 1))

  def toggleInvincibility(): Unit =
    app.isInvincible = !app.isInvincible
    storage.saveInvincible(app.isInvincible)

  // ---- what to tell people ----

  def isInvincible: Boolean = app.isInvincible
  def isInLevel: Boolean = app.levelsOnScreen.nonEmpty
  def isPaused: Boolean = app.director.isPaused
  def title: String = if app.state.isFinished then GameInfo.completedName else GameInfo.name
  /** The title, or the level's name. */
  def sceneName: String = app.levelsOnScreen.headOption.fold(title)(game => app.levelName(game.level.number))

object GameHost:
  private val Refresh = 1.0 / 60.0
  private val OnBar = Point(160.0, 16.0)
  private val OnQuit = Point(40.0, 16.0)

/** For runs that nobody hears. */
object Silence extends SoundPlayer:
  override def newSource(source: Int, sound: Sound): Unit = ()
  override def setGain(source: Int, gain: Float): Unit = ()
  override def play(source: Int): Unit = ()
  override def playIfIdle(source: Int): Unit = ()
  override def stop(source: Int): Unit = ()
  override def free(source: Int): Unit = ()
  override def playEffect(sound: Sound): Unit = ()
  override def startMusic(track: Sound): Unit = ()
  override def setMusicPlaying(playing: Boolean): Unit = ()
  override def setSuspended(suspended: Boolean): Unit = ()
  override def freeAll(): Unit = ()

/** Remembers for as long as it is there. */
final class MemoryStorage(private var game: Option[String] = None, oldProgress: Option[String] = None) extends GameStorage:
  private var isInvincible = false
  override def loadGame(): Option[String] = game
  override def saveGame(text: String): Unit = game = Some(text)
  override def loadOldProgress(): Option[String] = oldProgress
  override def loadInvincible(): Boolean = isInvincible
  override def saveInvincible(value: Boolean): Unit = isInvincible = value
