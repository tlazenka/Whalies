||| You have found the back door.
module Whale.Museum

import Data.String

%default total

||| There is one game in this repository that anybody has proven anything about.
public export
data Games = GrayWhale

||| Six paintings hang in it.
public export
data Art = DrydockAtLiverpool | TheCreation | InTheOmnibus | LasMeninas | TheScapegoat | PearlEarring

||| If you have seen one of these games, you have seen them all ...
seenThemAll : (g, h : Games) -> g = h
seenThemAll GrayWhale GrayWhale = Refl

||| ... and nobody can say that about paintings.
notTheSame : Not (LasMeninas = PearlEarring)
notTheSame Refl impossible

||| Games are not equal to Art. If they were, what is true of all games would be true of all paintings.
|||
||| (Whether games are art is another question. This one, for its part, has art in it.)
export
gamesAreNotArt : Not (Games = Art)
gamesAreNotArt same = notTheSame (paintings LasMeninas PearlEarring)
  where
    paintings : (a, b : Art) -> a = b
    paintings = replace {p = \kind => (a, b : kind) -> a = b} same seenThemAll

||| The sign on the wall. Whoever wants to put it up has to bring the proof.
export
sign : (0 proven : Not (Games = Art)) -> String
sign _ = unlines
  [ "Error: When unifying:"
  , "    Art = Art"
  , "and:"
  , "    Games = Art"
  , "Mismatch between: Art and Games."
  , ""
  , "gamesAreNotArt : Not (Games = Art)"
  , ""
  , "There is one game here, and six paintings hang in it." ]
