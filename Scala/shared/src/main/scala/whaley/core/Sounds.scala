package whaley.core

/** The files the game plays, in Assets. */
enum Sound(val file: String):
  case Bounce extends Sound("bounce01.wav")
  case Flame extends Sound("flame01.wav")
  case Jump extends Sound("jump01.wav")
  case Coin extends Sound("coin01.wav")
  case Goal extends Sound("goal01.wav")
  case Anvil extends Sound("bg01.mp3")
  case Knock extends Sound("knock.mp3")
  case Pause extends Sound("pause01.wav")
  /** The menu's music, and the music of a finished game: long, so front ends stream them. */
  case GrayMusic extends Sound("A.mp3")
  case GladMusic extends Sound("B.mp3")

object Sound:
  /** The short ones, to have ready; the rest is music. */
  val Effects: Vector[Sound] = Vector(Bounce, Flame, Jump, Coin, Goal, Anvil, Knock, Pause)

/** What the game asks of its platform. A sound "source" is one voice; every scene makes a set of its own, by number. */
enum Event:
  case SourceNew(source: Int, sound: Sound)
  case SourceGain(source: Int, gain: Float)
  /** From the beginning. */
  case SourcePlay(source: Int)
  /** Unless it is still playing. */
  case SourcePlayIfIdle(source: Int)
  case SourceStop(source: Int)
  /** It will not be used again. */
  case SourceFree(source: Int)
  /** A sound without a source. */
  case Effect(sound: Sound)
  /** Once; the music stops for a level and goes on for the menu, where a track that has run out starts over. */
  case MusicPlay(track: Sound)
  case MusicPause, MusicResume
  /** WhaleyApp.savedGame has something new to keep. */
  case Save

/** One of the game's voices, which plays one sound: CocosDenshion's CDSoundSource. */
final class SoundSource(app: WhaleyApp, number: Int):
  def setGain(gain: Float): Unit = app.emit(Event.SourceGain(number, gain))
  def play(): Unit = app.emit(Event.SourcePlay(number))
  def playIfIdle(): Unit = app.emit(Event.SourcePlayIfIdle(number))
  def stop(): Unit = app.emit(Event.SourceStop(number))
  def free(): Unit = app.emit(Event.SourceFree(number))
