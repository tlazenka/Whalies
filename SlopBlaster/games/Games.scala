package games

import slop.{Generator, World}

/** The games that there are, and the world of the tests. "make gen" writes the SQL and the C of each of them: see the
  * Makefile.
  */
object Games:
  val all: List[World] = List(snownose.SnowNose.world, trial.Trial.world)

  def main(args: Array[String]): Unit = sys.exit(Generator.run(all, args.toList))
