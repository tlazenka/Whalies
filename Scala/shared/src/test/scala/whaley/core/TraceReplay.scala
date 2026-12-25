package whaley.core

import scala.collection.mutable.HashMap
import whaley.cocos.*
import whaley.machine.Journal

/** An item of state as a recording has it. */
final class Expected(val text: String):
  /** The last step in which the port had it as well. */
  var step: Int = 0

  /** As a number; the text is the C library's, which gives every double and float back exactly. */
  lazy val number: Double = Expected.number(text)

object Expected:
  def number(text: String): Double = text match
    case "inf" => Double.PositiveInfinity
    case "-inf" => Double.NegativeInfinity
    case "nan" => Double.NaN
    case _ => text.toDouble

/** Plays a recording of the original game (Recordings/traces) on the port: the same launch, the same refreshes and touches.
  * After each, what it asked for and everything it is have to be the same. C/tests/replay.c explains the lines.
  */
final class TraceReplay(name: String, trace: String, withLook: Boolean = false, journal: Journal = Journal.Blank):
  /** Digests of everything drawn, in the look of 2010 and in that of 2026: see tests/pictures.txt beside the traces. */
  val pictures: PictureDigest = PictureDigest()
  val picturesOfLook: PictureDigest = PictureDigest()

  /** How far the replay is: before the launch, after a step whose lines are being read, or at the end of the recording. */
  private enum Progress:
    case Launching
    case Checking(step: Step)
    case Over

  /** Something that is done to the game. `drew` says whether a refresh gave a new frame; only then does the recording have a state,
    * and after everything that is no refresh.
    */
  private final class Step(val line: String, val isRefresh: Boolean, val drew: Boolean):
    var hasFrame = false

  private var progress: Progress = Progress.Launching
  private var screen = Size(320.0, 568.0)
  private var entry: Entry = Entry.AtMenu
  private val saved = new StringBuilder
  /** Made at the launch, when everything that it depends on has been read. */
  private lazy val app = WhaleyApp(WhaleyConfig(screen, entry, saved.toString, LevelNames.Of2010, journal))
  private lazy val dump = StateDump(app, Comparison(this))
  private val look = Look()

  /** What the recording and the port asked for in this step. */
  private val recorded = new StringBuilder
  private val asked = new StringBuilder
  /** The recording has only what has changed. */
  private val state: HashMap[String, Expected] = HashMap()
  private var steps = 0
  private var compared = 0
  private var framesRead = 0
  private var problemCount = 0
  private val report = new StringBuilder

  def frames: Int = framesRead
  /** The first differences, or nothing. */
  def problems: String = report.toString

  /** Whether the port did the same as the original. */
  def run(): Boolean =
    for line <- trace.linesIterator if line.nonEmpty && !hasEnded do read(line)
    if !hasEnded then problem("the recording is cut short")
    problemCount == 0

  private def hasEnded: Boolean = progress == Progress.Over || problemCount > 0

  private[core] def problem(text: String): Unit =
    if problemCount == 0 then
      val step = progress match
        case Progress.Checking(step) => step.line
        case Progress.Launching => "the launch"
        case Progress.Over => "the end"
      report.append(s"$name, frame $framesRead, at $step:")
    if problemCount < 12 then report.append(s"\n  $text")
    problemCount += 1

  // ---- the lines of a recording ----

  private def read(line: String): Unit =
    val rest = line.drop(2)
    line.charAt(0) match
      case 'M' => readCondition(rest.split(" ").toVector)
      case 'D' => saved.append(rest).append('\n')
      case 'O' => recorded.append(rest).append('\n')
      case 'F' => readFrame(rest.split(" ").toVector)
      case 'S' => readState(rest)
      case 'B' => follow(Step("launch", isRefresh = false, drew = true))
      case 'V' | 'I' | 'A' | 'E' =>
        finishStep()
        if !hasEnded then doStep(line, rest.split(" ").toVector)
      case _ => ()

  private def readCondition(words: Vector[String]): Unit = words match
    case Vector("screen", size) =>
      val sides = size.split("x").toVector.map(side => side.toDouble)
      screen = Size(sides(0), sides(1))
    case Vector("entry", "level", level, mode) => entry = Entry.InLevel(level.toInt, GameMode.of(mode.toInt))
    case _ => ()

  private def readFrame(words: Vector[String]): Unit =
    progress match
      case Progress.Checking(step) =>
        step.hasFrame = true
        if step.drew then
          if app.director.lastFrameTime != words(1).toDouble then
            problem(s"frame time: recorded ${words(1)}, now ${app.director.lastFrameTime}")
          if app.director.frameCount - 1 != words(0).toInt then problem("another frame number")
      case _ => problem("a frame without a step")
    framesRead += 1

  private def readState(rest: String): Unit =
    if rest.startsWith("-") then state.remove(rest.drop(1))
    else
      val equals = rest.indexOf("=")
      state(rest.take(equals)) = Expected(rest.drop(equals + 1))

  // ---- doing the same ----

  private def doStep(line: String, words: Vector[String]): Unit =
    val isRefresh = line.startsWith("V")
    val drew = isRefresh && app.refresh(words(1).toDouble)
    line.charAt(0) match
      case 'I' => doTouch(words)
      case 'A' => tellApp(words(0))
      case 'E' => progress = Progress.Over
      case _ => ()
    if !hasEnded then follow(Step(line, isRefresh, drew))

  private def doTouch(words: Vector[String]): Unit =
    def at: Point = Point(words(1).toDouble, words(2).toDouble)
    words(0) match
      case "b" => app.touchBegan(at)
      case "m" => app.touchMoved(at)
      case "e" => app.touchEnded()
      case _ => app.touchCancelled()

  private def tellApp(message: String): Unit = message match
    case "resign" => app.willResignActive()
    case "activate" => app.didBecomeActive()
    case "background" => app.didEnterBackground()
    case "foreground" => app.willEnterForeground()
    case "timechange" => app.significantTimeChange()
    case "memwarn" => () // which the game does not listen to
    case _ => problem(s"unknown message to the app: $message")

  private def follow(step: Step): Unit =
    progress = Progress.Checking(step)
    if withLook then look.watch(app)
    if step.drew then
      pictures.add(app.draws)
      if withLook then picturesOfLook.add(look.draws(app))
    app.takeEvents().foreach(event => asked.append(describe(event)))

  private def describe(event: Event): String = event match
    case Event.SourceNew(source, sound) => s"snd.source $source ${sound.file}\n"
    // The only gain in the game is one half.
    case Event.SourceGain(source, gain) => s"snd.gain $source ${if gain == 0.5f then "0.5" else "?"}\n"
    case Event.SourcePlay(source) => s"snd.play $source\n"
    // Asked, the recordings' sound engine always says it is idle.
    case Event.SourcePlayIfIdle(source) => s"snd.isplaying $source\nsnd.play $source\n"
    case Event.SourceStop(source) => s"snd.stop $source\n"
    case Event.SourceFree(source) => s"snd.free $source\n"
    case Event.Effect(sound) => s"snd.effect ${sound.file}\n"
    case Event.MusicPlay(track) => s"music.play ${track.file} 0\n"
    case Event.MusicPause => "music.pause\n"
    case Event.MusicResume => "music.resume\n"
    case Event.Save =>
      val text = app.savedGame.getOrElse("")
      s"save ${text.length} ${Digest.hex(Digest.ofText(text))}\n"

  // ---- comparing ----

  private def finishStep(): Unit = progress match
    case Progress.Checking(step) =>
      if asked.toString != recorded.toString then problem(s"asked for:\n$asked  recorded:\n$recorded")
      asked.clear()
      recorded.clear()
      if step.isRefresh && step.drew != step.hasFrame then problem(if step.drew then "drew a frame too many" else "drew no frame")
      if step.hasFrame || !step.isRefresh then
        steps += 1
        compared = 0
        dump.write()
        if compared != state.size then problem(s"the recording has ${state.size} items of state, the port $compared")
    case _ => problem("a step before the launch")

  /** What the recording has under this key, for Comparison. */
  private[core] def find(key: String): Option[Expected] =
    val found = state.get(key)
    found match
      case None => problem(s"$key: not in the recording")
      case Some(expected) =>
        if expected.step == steps then problem(s"$key: written twice")
        expected.step = steps
        compared += 1
    found

/** Numbers have to be the same to the last bit; only 0 and -0 count as the same. */
private final class Comparison(replay: TraceReplay) extends StateSink:
  private def check(key: String, value: => String)(isSame: Expected => Boolean): Unit =
    for expected <- replay.find(key) if !isSame(expected) do replay.problem(s"$key: recorded ${expected.text}, now $value")

  override def text(key: String, value: String): Unit = check(key, value)(expected => expected.text == value)
  override def bool(key: String, value: Boolean): Unit = text(key, if value then "1" else "0")
  override def int(key: String, value: Int): Unit = double(key, value.toDouble)
  override def double(key: String, value: Double): Unit = check(key, value.toString)(expected => expected.number == value)
  override def float(key: String, value: Float): Unit = check(key, value.toString)(expected => expected.number.toFloat == value)
  override def doubles(key: String, values: Vector[Double]): Unit =
    check(key, values.mkString(","))(expected => expected.text.split(",").toVector.map(part => Expected.number(part)) == values)
  override def asleep(key: String): Unit = replay.find(key)
