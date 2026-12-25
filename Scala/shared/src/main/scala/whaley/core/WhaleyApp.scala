package whaley.core

import scala.collection.mutable.ArrayBuffer
import whaley.cocos.*
import whaley.machine.Journal

/** The names of the six levels. Three paintings were replaced since 2010; the recorded games have the names of then. */
object LevelNames:
  val Today: Vector[String] =
    Vector("DRYDOCK AT LIVERPOOL", "THE CREATION", "IN THE OMNIBUS", "LAS MENINAS", "THE SCAPEGOAT", "PEARL EARRING")
  val Of2010: Vector[String] =
    Vector("DRYDOCK AT LIVERPOOL", "LIFE LINE", "HMS CALCUTTA", "LAS MENINAS", "LA BELLE DAME", "PEARL EARRING")

/** Where a game begins: at the menu, as the app does, or in a level from 1 to 6. */
enum Entry:
  case AtMenu
  case InLevel(number: Int, mode: GameMode)

/** How the app is started. `screen` is in points: 320 by 568, or by 480 for the first iPhones. `savedGame` is what
  * WhaleyApp.savedGame gave an earlier run; anything the game did not write counts as none. `journal` is told what every state
  * machine of the game does.
  */
final case class WhaleyConfig(screen: Size = Size(320.0, 568.0), entry: Entry = Entry.AtMenu, savedGame: String = "",
                              levelNames: Vector[String] = LevelNames.Today, journal: Journal = Journal.Blank)

/** The game: AppDelegate.m, and all a platform has to do with it. Every refresh of a 60 Hz display it hands on the
  * touches and calls `refresh`, paints `draws` when there is a new frame, and carries out the events.
  *
  * This is the C core (C/core) in Scala, which itself is the Objective-C game of 2010, and all three are held to the same
  * recordings: given the same touches at the same refreshes, their state is the same after every frame, to the last bit.
  */
final class WhaleyApp(config: WhaleyConfig):
  val director: Director = Director(config.screen)
  val state: GameState = SavedGame.read(config.savedGame).getOrElse(GameState.fresh(director.random))
  /** An extra the original does not have: flames do nothing to the whale. */
  var isInvincible: Boolean = false

  private var saved: Option[String] = None
  private val events: ArrayBuffer[Event] = ArrayBuffer()
  private var sources = 0
  private var levelScenes = 0

  config.entry match
    case Entry.InLevel(number, mode) => director.runWithScene(levelScene(state.levels(number - 1), mode))
    case Entry.AtMenu =>
      emit(Event.MusicPlay(if state.isFinished then Sound.GladMusic else Sound.GrayMusic))
      director.runWithScene(MainMenu(this))

  // ---- for the platform ----

  /** Whether there is a new frame: a paused game draws on every 15th refresh only. For a steady game pass the refresh's
    * number times WhaleyApp.FrameTime, counting from 1.
    */
  def refresh(timestamp: Double): Boolean = director.refresh(timestamp)
  def draws: DrawList = director.draws

  /** One finger, in points of the screen from the top left. */
  def touchBegan(at: Point): Unit = director.touchBegan(at)
  def touchMoved(at: Point): Unit = director.touchMoved(at)
  def touchEnded(): Unit = director.touchEnded()
  def touchCancelled(): Unit = director.touchCancelled()

  /** What there is to carry out since the last time, in this order. */
  def takeEvents(): Vector[Event] =
    val taken = events.toVector
    events.clear()
    taken

  /** What the game saved last, for the platform to keep. */
  def savedGame: Option[String] = saved

  // What iOS tells an app, for platforms that have the like. Resigning active is a call coming in, or a window that
  // loses the focus: the game stands still. In the background nothing is drawn; the game is saved on the way there.
  // A touch in progress is to be cancelled first.
  def willResignActive(): Unit = director.pause()
  def didBecomeActive(): Unit = director.resume()
  def didEnterBackground(): Unit =
    save()
    director.stopAnimation()
  def willEnterForeground(): Unit = director.startAnimation()
  def significantTimeChange(): Unit = director.skipTime()

  /** The scenes on screen, back to front: one, or two while one follows another. */
  def scenesOnScreen: Vector[Scene] = scenesIn(director.scene)
  private def scenesIn(scene: Scene): Vector[Scene] = scene match
    case change: SceneChange => scenesIn(change.incoming) ++ scenesIn(change.outgoing)
    case _ => Vector(scene)
  def levelsOnScreen: Vector[GameLayer] = scenesOnScreen.collect { case level: LevelScene => level.game }

  // ---- for the game ----

  def journal: Journal = config.journal

  /** The 4-inch screen, +[Helpers isiPhone5]. */
  def isTall: Boolean = config.screen.height >= 568.0
  def levelMap(number: Int): LevelMap = GameData.level(number, isTall)
  def levelName(number: Int): String = config.levelNames(number - 1)

  def levelScene(level: Level, mode: GameMode): Scene = LevelScene(this, GameLayer(this, level, mode))
  /** Level scenes are numbered, from 1, for the draw list. */
  def nextSceneNumber(): Int =
    levelScenes += 1
    levelScenes
  def changeScene(next: Scene): Unit = director.replaceScene(SceneChange(director, 0.5, next))

  /** +[GameState saveGameStateToFile] */
  def save(): Unit =
    saved = Some(SavedGame.write(state))
    emit(Event.Save)

  def emit(event: Event): Unit = events += event

  def soundSource(sound: Sound): SoundSource =
    val number = sources
    sources += 1
    emit(Event.SourceNew(number, sound))
    SoundSource(this, number)

object WhaleyApp:
  /** A refresh of a 60 Hz display in single precision: every multiple of it, and every difference between two, is exact,
    * so that each frame is given the same time. The recorded games have these refreshes.
    */
  val FrameTime: Double = (1.0f / 60.0f).toDouble

/** +[Whaley scene:withGameMode:]: the painting, the level, its bar and win screen, and what lies over them. */
final class LevelScene(app: WhaleyApp, val game: GameLayer) extends Scene(app.director):
  private val number = game.level.number
  private val panels = Panels(Bar(app, game), ScoreScreen(app, game))

  group = game.sceneNumber
  addPainting()
  add(game)
  add(panels.bar)
  add(panels.score)
  game.panels = Some(panels)
  // The sideways levels are lower than the 4-inch screen.
  if app.isTall && (number == 2 || number == 5) then addShade(Color.Black, 255, 24.0)
  if game.isUnderWater then addShade(Color(102, 102, 255), 128, size.height).role = Some(Part.Water)
  else if number != 3 then addScanlines()

  /** The original frees a level's sounds with it. But the level, its bar and its score keep each other, so a level that is never
    * left is never freed.
    */
  override def gone(): Unit = if game.isLeft then game.silence()

  private def addPainting(): Unit =
    val painting = Sprite(director)
    painting.role = Some(Part.Painting)
    painting.show(GameData.painting(number, app.isTall).whole)
    painting.anchor = Point.Zero
    painting.scaleX = (size.width / painting.size.width).toFloat
    painting.scaleY = (size.height / painting.size.height).toFloat
    painting.opacity = 190
    add(painting)

  /** From the bottom of the screen up. */
  private def addShade(color: Color, alpha: Int, height: Double): LayerColor =
    val shade = LayerColor(director, color, alpha, Size(size.width, height))
    shade.anchor = Point.Zero
    add(shade)
    shade

  private def addScanlines(): Unit =
    val scanlines = Sprite(director)
    scanlines.role = Some(Part.Scanlines)
    scanlines.show(GameData.scanlines(app.isTall).whole)
    scanlines.anchor = Point.Zero
    add(scanlines)
