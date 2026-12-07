# Project D&D(DND)

## Project Overview:
This is a project for D&D DMs who want to be able to play the game with their own rules(homebrew style) and `online asynchronously`.

---

## How it works:
Project D&D sets up a server and connects to a database hosted by `Supabase`. After connecting, users can send requests to the DM via the `curl` command.

---

## Currently supported endpoints:

### /submitAction
This is an endpoint that the `players` should use instead of the `DM`.
This endpoint allows `players` to submit their `actions` to the database for the `DM` to handle.
The `players` must provide a `description` for the action.
The `players` can't use this endpoint unless it's their turn.

### /reviewAction
This endpoint can only be used by the `DM`.
This endpoint allows the `DM` to change the status of an action from `pending` to allowed(true) or rejected(false).
The `DM` does it by adding a `"status": <false/true>` value to the body of the request. 
Unfortunately since the project is in a very early stage, `DMs` can't yet decide what happens after the action and let the `player` know.
But this is a feature that's being worked on.

### /login
This endpoint is for `players` instead of the `DM`.
`Players` call this endpoint to login to their account and get a 24 hour `session token` that lets them use some other endpoints.

### /log
This endpoint is for both `players` and the `DM`.
If used via `POST`, the caller must be the `DM`.
If used via `GET`, the caller must be a `player` with a valid `session token`.
Using this endpoint with `GET` returns all the things that were logged that the `player` can see.
Using it with `POST` requires the `DM` to add which turn the log happened on, which `players` can see the log and a `description`.
These values are represented by `happenedOnTurn`, `canSee` and `description` in order.
They should be added to the body of the `curl` request.

### /players
This endpoint can only be used by the `DM`.
This allows the `DM` to get all data that are not sensitive of all players.

### /me
This endpoint can be used by the `players`.
It returns the `player's` own data that isn't sensitive.

### /game
This endpoint can be used by both the `players` and the `DM`.
It returns the game data, but currently the game data does not contain anything sensitive so it returns everything. This will be changed in the future.

### /nextTurn
This endpoint can only be used by the `DM`.
It advances to the next turn and allows the next player to submit an action.
The `DM` must provide which `player` is going to move next via `nextPlayer` on the request's body.

---

## Known problems
The `DM` not being able to narrate what happened after a specific action happened.
If you need to do it right now you could send a `curl request` to the server via `/log` and add the `player's UUID` to the `canSee` part on the body.

`/game` returning everything because there is no sensitive data.
This will be addressed in the future to only return specific data.

The `DM` having to add the `player's UUID` when they have to provide a `player` for the endpoint.
This is not really a problem but it makes using the server hard.
This will be addressed later.

---

## Extra
This project was only tested on servers of `Render` and a local machine running Arch Linux.
It is unknown if it will work with any other machines.
Though it will `probably` work on Linux machines.

The server does not have to be local.
It can also be hosted on `Render`(Which is what I'm planning to do myself in the future.).