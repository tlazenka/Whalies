package whaley.core

import scala.collection.mutable.ArrayBuffer
import whaley.cocos.*

/** The whale met a bubble: from which side (-1 from its left), and whether it jumped off it. */
final case class Contact(bubble: Int, side: Int, isJump: Boolean)

/** What came of the last frame, for those who look on. The game reads none of it. */
final case class News(seconds: Double = 0.0, contacts: Vector[Contact] = Vector(), coins: Int = 0)

/** What the finger is doing, as far as a level knows. */
enum Finger:
  case Up
  /** It has come down there and not moved since. A level is not told when the system takes the touch away. */
  case Resting(at: Point)
  case Moving

/** The bar at the top of a level, and what it shows at the end. */
final class Panels(val bar: Bar, val score: ScoreScreen)

/** WhaleyScene.m: a level, and its rules. The order of the statements is the original's, and so is the arithmetic, down
  * to what is a whole number and what is not.
  */
final class GameLayer(app: WhaleyApp, val level: Level, mode: GameMode) extends Layer(app.director):
  import StageEvent.*

  val sceneNumber: Int = app.nextSceneNumber()
  val map: LevelMap = app.levelMap(level.number)
  val isUnderWater: Boolean = level.number >= 4
  /** The prize for having got through all levels: bubbles that never burst. */
  val hasInfiniteBubbles: Boolean = app.state.isFinished

  // A level that is taken up at a coin goes on as it was begun.
  if level.checkpoint.isEmpty then level.gameMode = mode
  level.totalCollectibles = 0

  /** With an extra bounce, and at the end of the game, a bubble can go right under the middle of the whale. */
  val allowsMiddleBounce: Boolean = level.gameMode == GameMode.ExtraBounce || hasInfiniteBubbles
  val defaultBounces: Int = if level.gameMode == GameMode.ExtraBounce then 3 else 2

  private var stageNow: Stage = Stage.Playing
  private var fingerNow: Finger = Finger.Up
  /** Whose turn it is to burn. */
  private var turnNow: Burns = Burns.Even
  /** The level and its panels know each other until it is left. */
  var panels: Option[Panels] = None

  // ---- what is in it ----

  private val moves = Moves(map, isUnderWater, app.journal)
  val sprite: WhaleSprite = WhaleSprite(director, app.state.isFinished, isPlayer = true)
  val goal: Sprite = Sprite(director)
  val spoutSheet: SpriteBatch = SpriteBatch(director)
  val spout: Sprite = Sprite(director)
  private val coinSheet = SpriteBatch(director)

  private var bubblesMade = 0
  private val bubblesNow: ArrayBuffer[Bubble] = ArrayBuffer()
  private val coinsNow: ArrayBuffer[Coin] = ArrayBuffer()

  app.emit(Event.MusicPause)
  isTouchEnabled = true
  addMap()
  private var whaleNow: Whale = moves.start(addThings())
  val flames: Vector[Flame] = for ((corner, burns), i) <- map.fires.zipWithIndex yield addFlame(corner, burns, i)
  addGoal()
  addSpout()

  private val bounceSound = app.soundSource(Sound.Bounce)
  private val flameSound = app.soundSource(Sound.Flame)
  private val jumpSound = app.soundSource(Sound.Jump)
  private val coinSound = app.soundSource(Sound.Coin)
  private val goalSound = app.soundSource(Sound.Goal)
  private val anvilSound = app.soundSource(Sound.Anvil)

  become(whaleNow)
  position = view(whaleNow.middle)
  takeTurns()
  private val gameLoop = every(0.0)(seconds => oneFrame(seconds))
  private val turns = every(2.0)(_ => takeTurns())
  if level.number == 1 || level.number == 4 then every(10.0)(_ => anvilSound.playIfIdle())

  /** For those who look on: how often the rules have run, and what came of it the last time. */
  var updates: Int = 0
  var news: News = News()

  def stage: Stage = stageNow
  def finger: Finger = fingerNow
  def turn: Burns = turnNow
  def whale: Whale = whaleNow
  def bubbles: Vector[Bubble] = bubblesNow.toVector
  def coinsLeft: Vector[Coin] = coinsNow.toVector
  /** Another scene is on its way. */
  def isLeft: Boolean = panels.isEmpty

  private def addMap(): Unit =
    val tiles = TileMap(director, map.tiles)
    tiles.role = Some(Part.Tiles)
    add(tiles, z = 1)
    val whaleSheet = SpriteBatch(director)
    add(whaleSheet, z = 2)
    whaleSheet.add(sprite)

  /** Bubbles and coins. Gives the place where the whale begins: the map's, or that of the last coin it took. */
  private def addThings(): Point =
    var start = map.start
    add(coinSheet)
    map.things.foreach:
      case LevelThing.OfBubble(corner) =>
        val bubble = newBubble(BubbleState.Resting(defaultBounces))
        bubble.position = Point(corner.x + bubble.scaledWidth / 2.0, corner.y + bubble.scaledHeight / 2.0)
        add(bubble, z = 4)
        bubblesNow += bubble
      case LevelThing.OfCoin(corner, number) =>
        if level.checkpoint.contains(number) then start = corner
        else if !level.captured.contains(number) then
          val coin = Coin(director, number)
          coin.position = Point(corner.x + coin.scaledWidth / 2.0, corner.y + coin.scaledHeight / 2.0)
          coinSheet.add(coin)
          coinsNow += coin
    start

  private def addFlame(corner: Point, burns: Burns, index: Int): Flame =
    val flame = Flame(director, if isUnderWater then GameData.Flame2 else GameData.Flame1, burns, index, app.journal)
    flame.position = Point((corner.x + flame.scaledWidth / 2.0).toInt.toDouble, (corner.y + flame.scaledHeight / 2.0).toInt.toDouble)
    add(flame, z = 3)
    flame

  private def addGoal(): Unit =
    goal.show(GameData.Goal.whole)
    goal.position = Point(map.goal.x + goal.scaledWidth / 2.0, map.goal.y + goal.scaledHeight / 2.0)
    add(goal)

  private def addSpout(): Unit =
    add(spoutSheet, z = 2)
    spoutSheet.isVisible = false
    spout.role = Some(Part.Spout)
    spout.show(GameData.Spout1)
    spout.anchor = Point.Zero
    spout.run(Change.Animate(Vector(GameData.Spout1, GameData.Spout2, GameData.Spout3, GameData.Spout4)).over((4.0f * 0.1f).toDouble).forever)
    spoutSheet.add(spout)

  private def newBubble(state: BubbleState): Bubble =
    bubblesMade += 1
    val image = if hasInfiniteBubbles then GameData.InfiniteBubble else GameData.Bubble
    val bubble = Bubble(director, image, bubblesMade, state, app.journal)
    if !hasInfiniteBubbles then bubble.color = Palette.Purple
    bubble

  /** The original does this when the level is freed. */
  def silence(): Unit =
    val sources = Vector(goalSound, coinSound, bounceSound, jumpSound, flameSound, anvilSound)
    sources.foreach(source => source.stop())
    sources.foreach(source => source.free())

  // ---- the stages of a level ----

  private def happen(event: StageEvent): Unit = stageNow = app.journal.next(StageMachine, stageNow, event)

  private def pause(): Unit =
    happen(BarTouched)
    sprite.color = Palette.Gray
    app.emit(Event.Effect(Sound.Pause))
    onExit()
    director.pause()
    panels.foreach(panels => panels.bar.showChoice())

  /** CONTINUE */
  def goOn(): Unit =
    happen(ContinueTouched)
    comeBack()

  private def comeBack(): Unit =
    sprite.color = Color.White
    director.resume()
    resume()
    onEnter()

  /** QUIT */
  def quit(): Unit =
    happen(QuitTouched)
    level.forgetProgress()
    app.save()
    director.resume()
    app.changeScene(MainMenu(app))
    panels = None
    sprite.color = Palette.Burnt
    sprite.flipY = true

  private def die(): Unit =
    happen(FlameTouched)
    flameSound.playIfIdle()
    sprite.color = Palette.Burnt
    sprite.flipY = true
    become(moves.burnt(whaleNow))
    isTouchEnabled = false
    sprite.run(Change.Wait.over(2.0) andThen Action.Call(() => panels.foreach(panels => retry(panels))))

  /** From the last coin, or the start. */
  private def retry(left: Panels): Unit =
    happen(TimeIsUp)
    left.bar.showProgress()
    comeBack()
    app.changeScene(app.levelScene(level, level.gameMode))
    panels = None

  private def win(): Unit =
    happen(GoalReached)
    spout.position = Point(whaleNow.at.x, whaleNow.at.y + Whale.Side - 1.0)
    spoutSheet.isVisible = true
    stop(gameLoop)
    stop(turns)
    isTouchEnabled = false
    remove(goal, isCleanedUp = false)
    goalSound.playIfIdle()
    sprite.run(Change.Wait.over(0.5) andThen Action.Call(() => panels.foreach(panels => showScore(panels.score))))

  private def showScore(score: ScoreScreen): Unit =
    happen(TimeIsUp)
    halt()
    score.show()

  /** Three seconds after the score has come up, or when somebody taps on it. */
  def moveOn(why: StageEvent): Unit =
    happen(why)
    app.changeScene(
      if level.number < GameState.NumLevels then app.levelScene(app.state.levels(level.number), level.gameMode) else MainMenu(app))
    panels = None

  // ---- the view ----

  /** +setViewpointCenter:: the view follows the whale, and stops at the edges of the map. */
  private def view(at: Point): Point =
    def from(place: Double, screen: Double, all: Double): Double =
      val half = screen / 2.0
      half - math.min(math.max(place, half).toInt.toDouble, all - half).toInt.toDouble
    Point(from(at.x, director.winSize.width, map.width), from(at.y, director.winSize.height, map.height))

  /** A tenth of the way in every frame. */
  private def follow(): Unit = position = position + (view(whaleNow.middle) - position) * 0.1f.toDouble

  private def become(whale: Whale): Unit =
    whaleNow = whale
    sprite.position = whale.at

  // ---- flames ----

  private def takeTurns(): Unit =
    turnNow = if turnNow == Burns.Odd then Burns.Even else Burns.Odd
    for flame <- flames if flame.burns != Burns.Always do
      if flame.burns == turnNow then flame.kindle() else flame.fade()

  // ---- bubbles and the finger ----

  private def take(bubble: Bubble, why: BubbleEvent): Unit =
    bubble.happen(why)
    remove(bubble)
    bubblesNow -= bubble

  private def warn(isOn: Boolean): Unit = panels.foreach(panels => panels.bar.warn(isOn))

  /** -checkTouchedProjectile: a finger on a bubble takes hold of it. Whether there was one. */
  private def grab(at: Point): Boolean =
    val touched = bubblesNow.find(bubble => bubble.isResting && Helpers.touch(at, bubble.circle, radius = 5))
    touched.foreach(bubble => bubble.grab(at, () => swollen(bubble)))
    touched.nonEmpty

  /** -enlargeProjectileOrRemove: a tap bursts a bubble. */
  private def swollen(bubble: Bubble): Unit = if bubble.isHeld then bubble.happen(BubbleEvent.Swollen) else take(bubble, BubbleEvent.Swollen)

  override def touchBegan(touch: Touch): Boolean =
    val onScreen = director.convertToGL(touch.location)
    if panels.exists(panels => panels.bar.isAt(onScreen)) then
      pause()
      false
    else
      val at = placeOf(touch)
      fingerNow = Finger.Resting(at)
      if !grab(at) && at.y < whaleNow.at.y + Whale.Side then blow(at)
      true

  override def touchMoved(touch: Touch): Unit =
    val at = placeOf(touch)
    fingerNow = Finger.Moving
    bubblesNow.find(bubble => bubble.isHeld) match
      case Some(bubble) => bubble.carry(at)
      case None => grab(at)

  override def touchEnded(touch: Touch): Unit =
    fingerNow = Finger.Up
    for bubble <- bubblesNow if bubble.isHeld do
      bubble.letGo()
      warn(false)

  /** A new bubble, beside the whale or right below it, no higher than its feet. */
  private def blow(at: Point): Unit =
    val whale = whaleNow
    val bubble = newBubble(BubbleState.Growing(defaultBounces))
    val feet = whale.at.y + (whale.air match
      case Air.Sinking(_, speed) => -1 - speed
      case Air.Falling(speed) => -1 - speed
      case _ => -1)
    val isRightBelow = at.y + bubble.scaledHeight > feet
    val y = math.max(0.0, if isRightBelow then feet else at.y)

    val offset = at.x - whale.middle.x
    val isAside = !allowsMiddleBounce || math.abs(offset) > Whale.Side / 2.0 + 6.0
    if isAside then sprite.flipX = offset >= 0.0
    val x = if !isAside then whale.middle.x else if sprite.flipX then whale.at.x + Whale.Side + 1.0 else whale.at.x

    if bubblesNow.length >= GameLayer.MaxBubbles then take(bubblesNow(0), BubbleEvent.MadeRoom)
    bubble.position = Point(x, whale.at.y)
    bubble.scale = 0.0f
    add(bubble, z = 4)
    bubble.grow(Point(x, y), isAtOnce = isRightBelow)
    bubblesNow += bubble
    level.bubblesUsed += 1

  // ---- the rules, once a frame ----

  /** -gameLoop: */
  private def oneFrame(seconds: Double): Unit =
    level.totalTime += seconds
    if !app.isInvincible && !stageNow.isDead && isInFlame then die()
    become(moves.oneFrame(whaleNow, stageNow.isDead))
    val contacts: Vector[Contact] = if stageNow.isDead || whaleNow.air.isRising then Vector() else meetBubbles()
    val coins = if stageNow.isDead then 0 else takeCoins()
    if !stageNow.isDead then
      if isTouching(Helpers.circle(goal)) then win()
      follow()
    updates += 1
    news = News(seconds, contacts, coins)

  private def isInFlame: Boolean =
    flames.exists(flame => flame.isBurning && Helpers.touch(whaleNow.bounds, flame.circle, radius = -4, width = -2, height = -2))

  /** Whatever the whale meets has to be a pixel closer than it looks. */
  private def isTouching(circle: Circle): Boolean = Helpers.touch(whaleNow.bounds, circle, radius = -1, width = -1)

  /** The whale meets the bubbles, one after the other. */
  private def meetBubbles(): Vector[Contact] =
    val there = bubblesNow.filter(bubble => !bubble.isGrowing).toVector
    val held = there.filter(bubble => bubble.isHeld)
    val contacts = there.filter(bubble => isTouching(bubble.circle)).flatMap(bubble => meet(bubble))
    for bubble <- there do
      // Also of one that the whale has just swallowed.
      if held.contains(bubble) then warn(flames.exists(flame => Helpers.overlap(bubble.circle, flame.circle)))
      if bubble.isUsedUp then
        if bubble.isHeld then warn(false)
        take(bubble, BubbleEvent.UsedUp)
    // A bubble has come to a finger that rests.
    fingerNow match
      case Finger.Resting(at) if held.isEmpty => grab(at)
      case _ => ()
    contacts

  private def meet(bubble: Bubble): Option[Contact] =
    val circle = bubble.circle
    val way = whaleNow.middle - circle.middle
    if math.abs(way.x) <= Whale.Side / 16.0 && math.abs(way.y) <= Whale.Side / 16.0 then
      take(bubble, BubbleEvent.Swallowed)
      None
    else
      val isJump = way.y >= circle.radius
      if isJump then
        jumpSound.playIfIdle()
        become(moves.thrownUp(whaleNow, circle))
      else
        bounceSound.playIfIdle()
        become(moves.pushed(whaleNow, circle))
      // One that is carried can push for as long as it likes.
      if !hasInfiniteBubbles && (isJump || !bubble.isHeld) then bubble.happen(BubbleEvent.Bounced)
      val side = if way.x < 0.0 then -1 else if way.x > 0.0 then 1 else if sprite.flipX then -1 else 1
      Some(Contact(bubble.number, side, isJump))

  private def takeCoins(): Int =
    val taken = coinsNow.filter(coin => isTouching(coin.circle)).toVector
    for coin <- taken do
      coinSound.play()
      level.totalCollectibles += 1
      level.captured += coin.number
      level.checkpoint = Some(coin.number)
      coinSheet.remove(coin)
      coinsNow -= coin
      panels.foreach(panels => panels.bar.showCoins())
    taken.length

object GameLayer:
  private val MaxBubbles = 500
