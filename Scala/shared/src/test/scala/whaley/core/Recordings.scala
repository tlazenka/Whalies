package whaley.core

/** A recorded game of the original: how many frames it has, and the digests of everything that the original look draws in them, and
  * today's.
  */
final case class Recording(name: String, frames: Int, pictures: String, picturesOfLook: String):
  def trace: String = TestFiles.read(s"${TestSettings.traces}/$name.trace")

  /** The saved game that it starts from. */
  def savedGame: String = trace.linesIterator.filter(line => line.startsWith("D ")).map(line => line.drop(2) + "\n").mkString

/** The 42 that all versions are held to, in Recordings, and a few that were made for the state machines, in src/test/recordings.
  * TestSettings is made by build.sbt, and TestFiles is the platform's.
  */
object Recordings:
  val all: Vector[Recording] = TestSettings.pictures.flatMap(file => listedIn(TestFiles.read(file)))

  /** The lines of pictures.txt */
  private def listedIn(text: String): Vector[Recording] =
    for line <- text.linesIterator.toVector if line.nonEmpty && !line.startsWith("#") yield
      val words = line.split(" +")
      Recording(words(0), words(1).toInt, words(2), words(3))

  def named(name: String): Recording = all.find(recording => recording.name == name).get
