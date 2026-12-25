package whaley.core

import whaley.cocos.*

/** WhaleyHud: the bar at the top of a level, with its name or the coins taken, and, when paused, CONTINUE and QUIT. */
final class Bar(app: WhaleyApp, game: GameLayer)
    extends LayerColor(app.director, Color.Black, 255, Size(app.director.winSize.width, 32.0)):
  private def write(text: String): Label = Label(director, GameData.GameFont, text)

  val name: Label = write(app.levelName(game.level.number))
  val coin: CoinSprite = CoinSprite(director)
  val coins: Label = write("x0")
  val quitWhale: WhaleSprite = WhaleSprite(director, app.state.isFinished)
  val goOn: Label = write("CONTINUE")
  val quit: Label = write("QUIT")
  val goOnWhale: WhaleSprite = WhaleSprite(director, app.state.isFinished)
  val warning: Label = write("!")

  isPlacedByCorner = false
  position = Point(size.width / 2.0, director.winSize.height - size.height / 2.0)
  layOut()

  private def layOut(): Unit =
    val width = size.width
    val middle = size.height / 2.0
    name.position = Point(width / 2.0, middle)

    val coinSheet = SpriteBatch(director)
    add(coinSheet)
    coinSheet.add(coin)
    coin.scale = 0.5f
    coin.anchor = Point(0.0, 0.5)
    coin.position = Point(0.0, middle)
    coins.anchor = Point(0.0, 0.5)
    coins.position = Point(coin.scaledWidth, middle)
    showProgress()
    add(name)
    add(coins)

    val whaleSheet = SpriteBatch(director)
    add(whaleSheet)
    quitWhale.scale = 0.5f
    quitWhale.anchor = Point(0.0, 0.5)
    quitWhale.position = Point(4.0, middle)
    quitWhale.color = Palette.Burnt
    quitWhale.flipY = true
    whaleSheet.add(quitWhale)

    goOn.anchor = Point(1.0, 0.5)
    quit.anchor = Point(0.0, 0.5)
    goOn.position = Point(width, middle)
    quit.position = Point(quitWhale.scaledWidth + quitWhale.position.x + 4.0, middle)
    add(goOn)
    add(quit)

    goOnWhale.scale = 0.5f
    goOnWhale.anchor = Point(1.0, 0.5)
    goOnWhale.position = Point(goOn.position.x - goOn.size.width - 4.0, middle)
    whaleSheet.add(goOnWhale)

    warning.isVisible = false
    warning.anchor = Point(0.5, 0.5)
    warning.position = Point(width / 2.0, middle)
    add(warning)

  def isAt(onScreen: Point): Boolean =
    Rect(position.x - size.width / 2.0, position.y - size.height / 2.0, size.width, size.height).contains(onScreen)

  private def showButtons(isOn: Boolean): Unit =
    Vector(goOnWhale, quitWhale, goOn, quit).foreach(button => button.isVisible = isOn)

  /** While the game is played: the level's name, until a coin is taken. */
  def showProgress(): Unit =
    showButtons(false)
    val hasCoins = game.level.captured.nonEmpty
    name.isVisible = !hasCoins
    coins.isVisible = hasCoins
    coin.isVisible = hasCoins

  def showCoins(): Unit =
    name.isVisible = false
    coins.isVisible = true
    coin.isVisible = true
    coins.text = s"x${game.level.totalCollectibles}"

  /** The bubble in hand is over a flame. */
  def warn(isOn: Boolean): Unit =
    if warning.isVisible != isOn then
      warning.isVisible = isOn
      if isOn && name.isVisible then name.isVisible = false
      else if !coins.isVisible then name.isVisible = true

  /** While the game is paused. Then the bar takes the touches, wherever they are. */
  def showChoice(): Unit =
    isTouchEnabled = true
    showButtons(true)
    Vector(name, coins, warning, coin).foreach(part => part.isVisible = false)

  override def touchBegan(touch: Touch): Boolean =
    val at = placeOf(touch)
    val isOnQuit = Rect(at.x, at.y, 1.0, 1.0).intersects(Rect(0.0, 0.0, quit.size.width + quit.position.x, size.height))
    if isOnQuit then game.quit()
    else
      isTouchEnabled = false
      showProgress()
      game.goOn()
    !isOnQuit

/** WhaleyWinScreen: what the level was worth, and the way to the next. */
final class ScoreScreen(app: WhaleyApp, game: GameLayer) extends LayerColor(app.director, Color.Black, 255, app.director.winSize):
  import ScoreScreen.*

  private def write(text: String): Label = Label(director, GameData.GameFont, text)

  val name: Label = write(app.levelName(game.level.number))
  /** Never shown, but it is there. */
  val push: Label = write("PUSH SCREEN")
  /** Coins, bubbles, time, "SCORE", "HI" and the numbers of the last two, once the level is won. */
  var lines: Vector[Label] = Vector()

  isPlacedByCorner = false
  position = Point(size.width / 2.0, size.height / 2.0)
  add(name)
  push.isVisible = false
  add(push)
  isVisible = false

  def show(): Unit =
    val level = game.level
    // A saved game may say anything; there are scores for three modes.
    val score = level.scores.lift(level.gameMode.number)
    score.foreach(score => score.highScore = math.max(level.worth, score.highScore))
    lines = layOut(level, score.fold(0)(score => score.highScore))
    record(level, score)
    isVisible = true
    isTouchEnabled = true
    run(Change.Wait.over(3.0) andThen Action.Call(() => leave(StageEvent.TimeIsUp)))
    lines.takeRight(2).foreach(number => blink(number))

  private def layOut(level: Level, highScore: Int): Vector[Label] =
    val coins = write(s"      x ${level.totalCollectibles}")
    val bubbles = write(s"      x ${level.bubblesUsed}")
    val time = write(s"   TIME ${level.totalTime.toInt}")
    val title = write("  SCORE ")
    val points = write(level.worth.toString)
    val highTitle = write("     HI ")
    val high = write(highScore.toString)
    val all = Vector(coins, bubbles, time, title, highTitle, high, points)
    all.foreach(line => line.anchor = Point(0.0, 0.5))

    coins.position = Point(Margin, size.height / 2.0 + coins.size.height * 3.0)
    bubbles.position = below(coins)
    time.position = below(bubbles)
    title.position = Point(Margin, time.position.y - time.size.height * 2.0)
    highTitle.position = below(title)
    high.position = Point(Margin + highTitle.size.width, highTitle.position.y)
    points.position = Point(Margin + title.size.width, title.position.y)
    name.position = Point(size.width / 2.0, coins.position.y + coins.size.height * 2.0)
    push.position = Point(size.width / 2.0, -(push.size.height / 2.0))
    all.foreach(line => add(line))

    val coinSheet = SpriteBatch(director)
    add(coinSheet)
    val coin = CoinSprite(director)
    coinSheet.add(coin)
    coin.scale = 0.5f
    coin.anchor = Point(0.0, 0.5)
    coin.position = Point(Margin + 64.0, coins.position.y)
    addBubble(level, bubbles.position.y)
    all

  private def addBubble(level: Level, y: Double): Unit =
    val bubble = Sprite(director)
    bubble.show((if app.state.levelsAchieved >= GameState.NumLevels then GameData.InfiniteBubble else GameData.Bubble).whole)
    if !app.state.isFinished then
      bubble.color = if level.gameMode == GameMode.ExtraBounce then Palette.Magenta else Palette.Purple
    bubble.scale = 0.125f
    bubble.anchor = Point(0.0, 0.5)
    bubble.position = Point(Margin + 64.0, y)
    add(bubble)

  private def blink(label: Label): Unit =
    label.run((Change.Wait.over(0.5) andThen Action.Call(() => label.isVisible = !label.isVisible)).forever)

  /** What the player has achieved with it, which is then saved. */
  private def record(level: Level, score: Option[Score]): Unit =
    val state = app.state
    if level.number == GameState.NumLevels && state.levelsAchieved == GameState.NumLevels then
      // The game is won. The letters in which the new title differs are whole again.
      state.poppedLetters(1) = false
      state.poppedLetters(3) = false
      app.emit(Event.MusicPlay(Sound.GladMusic))
      state.hasExtraBounce = false
    state.levelsAchieved = math.max(level.number + 1, state.levelsAchieved)
    for score <- score do
      score.bestBubblesUsed = math.min(score.bestBubblesUsed, level.bubblesUsed)
      score.bestCollectiblesCaptured = math.max(score.bestCollectiblesCaptured, level.totalCollectibles)
      score.bestTime = math.min(score.bestTime, level.totalTime)
    level.forgetProgress()
    app.save()

  override def touchEnded(touch: Touch): Unit = leave(StageEvent.ScoreTapped)

  private def leave(why: StageEvent): Unit =
    isTouchEnabled = false
    game.moveOn(why)

private object ScoreScreen:
  private val Margin = 64.0

  private def below(line: Label): Point = Point(Margin, line.position.y - line.size.height)
