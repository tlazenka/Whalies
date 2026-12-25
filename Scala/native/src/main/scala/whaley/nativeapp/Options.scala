package whaley.nativeapp

import java.io.File
import scala.annotation.tailrec
import whaley.core.GameState

/** What the program is started for. */
private enum Errand:
  case Play, Help
  /** Draws so many frames of a demonstration, and ends. */
  case Smoke(frames: Int)
  /** Plays so many refreshes twice without a window, and compares. */
  case Headless(refreshes: Int)

private final case class Options(errand: Errand = Errand.Play, assets: Option[File] = None, level: Option[Int] = None, width: Int = 480,
                                 height: Int = 852, isOriginalLook: Boolean = false, isMotionReduced: Boolean = false,
                                 showsStates: Boolean = false)

private object Options:
  val usage: String =
    """Gray Whale - Scala Native / S2D
      |Usage: gray-whale-scala-s2d [--assets DIRECTORY] [--level 1..6]
      |           [--width N] [--height N] [--look 2010|2026] [--reduced-motion]
      |           [--states] [--smoke [FRAMES] | --headless [TICKS]] [--help]
      |
      |Assets default to ./target/assets, ./Scala/target/assets, or an assets
      |directory beside the executable. WHALEY_ASSET_ROOT also sets the directory.
      |The game starts at its menu; --level starts in a level. --look 2010 draws
      |exactly what the original drew. --states writes down what the game's state
      |machines do.
      |Click a painting to play; hold it for a second to see it, and click to close.
      |M/Escape returns to the menu. Escape in the menu ends the program.
      |--smoke draws 120 frames by default and exits; use Xvfb on a Linux CI host.
      |OpenGL, shader and asset errors fail the process.
      |--headless plays 600 frames by default twice, checks that both games are the
      |same, and exits without loading assets or opening a window.
      |""".stripMargin

  def parse(args: Array[String]): Options =
    if args.contains("--help") || args.contains("-h") then Options(errand = Errand.Help)
    else
      val options = read(args.toList, Options())
      require(options.level.forall(level => level <= GameState.NumLevels), s"There are levels 1 to ${GameState.NumLevels}")
      require(options.width >= 160 && options.height >= 284, "The window must be at least 160 x 284")
      options

  /** One option after the other. */
  @tailrec
  private def read(args: List[String], options: Options): Options = args match
    case Nil => options
    case "--assets" :: directory :: rest => read(rest, options.copy(assets = Some(File(directory))))
    case "--level" :: level :: rest => read(rest, options.copy(level = Some(positive("--level", level))))
    case "--width" :: width :: rest => read(rest, options.copy(width = positive("--width", width)))
    case "--height" :: height :: rest => read(rest, options.copy(height = positive("--height", height)))
    case "--look" :: year :: rest => read(rest, options.copy(isOriginalLook = isOriginal(year)))
    case "--reduced-motion" :: rest => read(rest, options.copy(isMotionReduced = true))
    case "--states" :: rest => read(rest, options.copy(showsStates = true))
    case "--smoke" :: count :: rest if !count.startsWith("--") => read(rest, sendOn(options, Errand.Smoke(positive("--smoke", count))))
    case "--smoke" :: rest => read(rest, sendOn(options, Errand.Smoke(120)))
    case "--headless" :: count :: rest if !count.startsWith("--") =>
      read(rest, sendOn(options, Errand.Headless(positive("--headless", count))))
    case "--headless" :: rest => read(rest, sendOn(options, Errand.Headless(600)))
    case ("--assets" | "--level" | "--width" | "--height" | "--look") :: _ =>
      throw IllegalArgumentException(s"Missing value after ${args.head}")
    case other :: _ => throw IllegalArgumentException(s"Unknown argument '$other'.\n$usage")

  private def positive(name: String, value: String): Int = value.toIntOption.filter(number => number > 0)
    .getOrElse(throw IllegalArgumentException(s"$name requires a positive integer, got '$value'"))

  private def isOriginal(year: String): Boolean = year match
    case "2010" => true
    case "2026" => false
    case _ => throw IllegalArgumentException(s"There is no look of $year; choose 2010 or 2026")

  private def sendOn(options: Options, errand: Errand): Options =
    if options.errand == Errand.Play then options.copy(errand = errand)
    else throw IllegalArgumentException("Choose --smoke or --headless, once")
