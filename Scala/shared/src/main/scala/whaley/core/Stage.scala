package whaley.core

import whaley.machine.Machine

/** How far a level has got. */
enum Stage:
  case Playing, Paused
  /** The whale is dead, and one can see that for two seconds. */
  case Burnt
  /** It has got to the goal, and one can see that for half a second. */
  case AtGoal
  /** What it was worth is on show, for three seconds or until somebody taps. */
  case Scored
  /** The three ways out: to the menu, to the same level again, and to the next one. The level is still on screen while the
    * scenes change.
    */
  case Quit, Retrying, MovingOn

  def isPaused: Boolean = this == Paused || this == Quit
  def isDead: Boolean = this == Burnt || this == Retrying
  def hasWon: Boolean = this == AtGoal || this == Scored || this == MovingOn

enum StageEvent:
  case BarTouched, ContinueTouched, QuitTouched
  case FlameTouched, GoalReached
  case TimeIsUp, ScoreTapped

object StageMachine extends Machine[Stage, StageEvent]:
  import Stage.*, StageEvent.*

  override val name: String = "Stage"

  override val table: PartialFunction[(Stage, StageEvent), Stage] =
    case (Playing, BarTouched) => Paused
    case (Paused, ContinueTouched) => Playing
    case (Paused, QuitTouched) => Quit

    case (Playing, FlameTouched) => Burnt
    case (Burnt, TimeIsUp) => Retrying

    case (Playing, GoalReached) => AtGoal
    case (AtGoal, TimeIsUp) => Scored
    case (Scored, TimeIsUp | ScoreTapped) => MovingOn

    // The original does not stop its clock when somebody taps. If the three seconds are over during the change of scenes, the
    // next level is begun a second time.
    case (MovingOn, TimeIsUp) => MovingOn
    // Two taps between two refreshes of the display: the bar has not been told yet that the level is over.
    case (Quit, QuitTouched) => Quit
    case (Quit, ContinueTouched) => Playing
