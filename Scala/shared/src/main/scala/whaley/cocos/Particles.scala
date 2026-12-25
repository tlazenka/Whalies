package whaley.cocos

import scala.collection.mutable.ArrayBuffer

/** What a spray of particles is like: so many of them within `duration` seconds, each for about `life` seconds, in all
  * directions. Variances go either way.
  */
final case class Spray(image: Texture, count: Int, duration: Float, life: Float, lifeVariance: Float, speed: Float, speedVariance: Float,
                       startSize: Float, startSizeVariance: Float, endSize: Float)

/** tCCParticle. Life, places and directions are double precision and everything else is single, as in the original. */
final class Particle(val start: Point, val direction: Point, val sizeChange: Float, val alphaChange: Float, var timeToLive: Double,
                     var size: Float):
  var position: Point = Point.Zero
  var alpha: Float = 1.0f

  def move(seconds: Double): Unit =
    position = position + direction * seconds
    alpha = (alpha + alphaChange * seconds).toFloat
    size = math.max(0.0f, (size + sizeChange * seconds).toFloat)

/** CCParticleSystemQuad in gravity mode, which removes itself when it is over: small images that fly apart, change and die. */
final class ParticleSpray(director: Director, spray: Spray) extends Node(director), Task:
  /** Where the particles come from. `owed` is the time for which there have not been any yet. */
  private enum Source:
    case Flowing(elapsed: Float, owed: Float)
    case Dry

  private var source: Source = Source.Flowing(0.0f, 0.0f)
  private val alive: ArrayBuffer[Particle] = ArrayBuffer()

  director.scheduler.updates.add(this, this)

  def particles: Vector[Particle] = alive.toVector
  def isFlowing: Boolean = source != Source.Dry
  /** For how long, and what it owes. */
  def times: (Float, Float) = source match
    case Source.Flowing(elapsed, owed) => (elapsed, owed)
    case Source.Dry => (spray.duration, 0.0f)

  override def isDone: Boolean = !isFlowing && alive.isEmpty

  /** -update: */
  override def step(seconds: Double): Unit =
    source match
      case Source.Dry => ()
      case Source.Flowing(before, owed) =>
        val elapsed = (before + seconds).toFloat
        val rest = emit(if alive.length < spray.count then (owed + seconds).toFloat else owed)
        source = if spray.duration < elapsed then Source.Dry else Source.Flowing(elapsed, rest)
    age(seconds)
    if isDone then parent.foreach(owner => owner.remove(this))

  /** As many as are due. Gives the time for which none was. */
  private def emit(due: Float): Float =
    val interval = 1.0f / (spray.count.toFloat / spray.duration)
    var owed = due
    while alive.length < spray.count && owed > interval do
      alive += launch()
      owed -= interval
    owed

  /** The last one takes the place of one that dies. */
  private def age(seconds: Double): Unit =
    var i = 0
    while i < alive.length do
      val particle = alive(i)
      particle.timeToLive -= seconds
      if particle.timeToLive > 0.0 then
        particle.move(seconds)
        i += 1
      else
        val last = alive.remove(alive.length - 1)
        if i < alive.length then alive(i) = last

  /** -initParticle: takes nineteen numbers from random(), which the game shares, whatever becomes of them: this one has no
    * gravity, does not spin, and is white.
    */
  private def launch(): Particle =
    val random = director.random
    def skip(count: Int): Unit = for _ <- 0 until count do random.random()
    val life = math.max(0.0, (spray.life + spray.lifeVariance * random.minus1To1()).toDouble)
    skip(10) // where it starts, and its first and last colour
    val size = math.max(0.0f, spray.startSize + spray.startSizeVariance * random.minus1To1())
    skip(3) // its last size, and how it is turned
    val heading = (90.0f + 360.0f * random.minus1To1()) * 0.01745329252f
    val pace = spray.speed + spray.speedVariance * random.minus1To1()
    skip(2) // what pulls at it
    Particle(convertToWorldSpace(Point.Zero), Point(Trig.cos(heading).toDouble * pace, Trig.sin(heading).toDouble * pace),
      ((spray.endSize - size) / life).toFloat, (-1.0f / life).toFloat, life, size)

  private def byte(value: Float): Int = if !(value > 0.0f) then 0 else if value >= 255.0f then 255 else value.toInt

  override protected[whaley] def draw(list: DrawList, transform: Transform): Unit =
    val here = convertToWorldSpace(Point.Zero)
    for particle <- alive do
      // The dust stays where it was made when what made it moves.
      val x = particle.position.x - (here.x - particle.start.x)
      val y = particle.position.y - (here.y - particle.start.y)
      val half = particle.size / 2.0f
      val left = (x - half).toFloat
      val bottom = (y - half).toFloat
      val patch = Patch(left, bottom, (x + half).toFloat - left, (y + half).toFloat - bottom, transform, Color.White,
        byte(particle.alpha * 255.0f), None, list.group)
      list += Draw.Image(patch, spray.image.index, spray.image.whole.source, flipX = false, flipY = false, isAdded = true)
