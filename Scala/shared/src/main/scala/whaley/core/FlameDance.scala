package whaley.core

/** How a flame is turned: whole steps of thirty degrees, and a little to the side. */
final case class FlamePose(offsetX: Double, clockwiseSteps: Int)

/** Every third flame spins, every third spins the other way, and the rest step from side to side. Three seconds a spin
  * and 1.2 a dance: together they start over every six. The counterpart of the C look's WhaleyFlameMotion.h.
  */
object FlameDance:
  private val steps = Vector(0, 1, 2, 1, 0, -1, -2, -1)
  /** A tick that is off by a hair still counts. */
  private val Hair = 1e-9

  val Still: FlamePose = FlamePose(0.0, 0)

  def advance(elapsed: Double, seconds: Double): Double =
    if seconds > 0.0 then (elapsed + math.min(seconds, 0.25)) % 6.0 else elapsed

  def pose(index: Int, elapsed: Double): FlamePose =
    val quarter = math.floor(elapsed / 0.25 + Hair).toInt % 12
    index % 3 match
      case 0 => FlamePose(0.0, quarter)
      case 1 => FlamePose(0.0, -quarter)
      case _ => FlamePose(steps(math.floor(elapsed / 0.15 + Hair).toInt % 8).toDouble, 0)
