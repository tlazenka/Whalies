package whaley.cocos

/** The C library's random(), which nothing in the game seeds, so that every launch draws the same numbers: the BSD
  * additive-feedback generator with 31 words, seeded with 1.
  */
final class Random:
  private val state: Array[Int] = new Array[Int](31)
  private var front = 3
  private var rear = 0
  /** How many numbers `random` has given. */
  var calls: Int = 0

  state(0) = 1
  for i <- 1 until 31 do state(i) = Random.next(state(i - 1))
  for _ <- 0 until 310 do advance()

  private def advance(): Int =
    state(front) = state(front) + state(rear)
    val result = state(front) >>> 1
    front = (front + 1) % 31
    rear = (rear + 1) % 31
    result

  /** From 0 to 0x7fffffff. */
  def random(): Int =
    calls += 1
    advance()

  /** CCRANDOM_MINUS1_1() */
  def minus1To1(): Float = random().toFloat / 1073741823.0f - 1.0f

object Random:
  /** The number after this one, for Park and Miller's "minimal standard" generator. */
  private def next(word: Int): Int =
    val after = 16807 * (word % 127773) - 2836 * (word / 127773)
    if after < 0 then after + 2147483647 else after

  /** The numbers 0 to `size` - 1 in another order. That is rand(), a generator of its own on iOS, whose seed is 0 here. */
  def shuffled(size: Int): Vector[Int] =
    val order = new Array[Int](size)
    for i <- 0 until size do order(i) = i
    var seed = 123459876 // what rand() takes for 0
    for i <- (0 until size).reverse do
      seed = next(seed)
      val j = seed % (i + 1)
      val other = order(j)
      order(j) = order(i)
      order(i) = other
    order.toVector

/** sinf() and cosf(). C libraries (and browsers) differ in the last bit of these, which would make the game depend on
  * where it runs, so every platform gets this answer: worked out in double precision and rounded once, which is the
  * correctly rounded result for the few turns that occur. The C core has the same two (core/wy_trig.c).
  */
object Trig:
  def sin(x: Float): Float = quadrant(x.toDouble, 0).toFloat
  def cos(x: Float): Float = quadrant(x.toDouble, 1).toFloat

  private def quadrant(x: Double, shift: Int): Double =
    if x - x != 0.0 then x - x // not a number, or infinite
    else
      val turns = math.floor(x * 6.36619772367581382433e-01 + 0.5)
      // pi/2 in two pieces, the first exact when multiplied
      val r = (x - turns * 1.57079632673412561417e+00) - turns * 6.07710050650619224932e-11
      ((turns - 4.0 * math.floor(turns * 0.25)).toInt + shift) % 4 match
        case 0 => sinNearZero(r)
        case 1 => cosNearZero(r)
        case 2 => -sinNearZero(r)
        case _ => -cosNearZero(r)

  private def sinNearZero(x: Double): Double =
    val z = x * x
    val v = z * x
    val r = 8.33333333332248946124e-03 + z * (-1.98412698298579493134e-04 + z * (2.75573137070700676789e-06 +
      z * (-2.50507602534068634195e-08 + z * 1.58969099521155010221e-10)))
    x + v * (-1.66666666666666324348e-01 + z * r)

  private def cosNearZero(x: Double): Double =
    val z = x * x
    val r = z * (4.16666666666666019037e-02 + z * (-1.38888888888741095749e-03 + z * (2.48015872894767294178e-05 +
      z * (-2.75573143513906633035e-07 + z * (2.08757232129817482790e-09 + z * -1.13596475577881948265e-11)))))
    val hz = 0.5 * z
    val w = 1.0 - hz
    w + (((1.0 - w) - hz) + z * r)
