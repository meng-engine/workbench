# The design

workbench is what two interfaces have in common that are made of plugins and shared by people and agents: Meng Studio, where things are made, and a desktop, where programs run. Neither knows the other.

## Parts

| Part | What it is |
|---|---|
| Manifest (`plugin@1`) | a plugin's name, version, role and tier; what it contributes and where; what activates it; what it requires; the most its operations may do (openas's effects); its author |
| Host | finds plugins, enables and activates them by events, serves each as a subject, reloads one that changed, and says why one failed |
| Script | a context of its own with the language alone: no files, no network, no clock; what it wants of others it asks through the plugin's session |
| Service | a plugin that is a program: spoken to on its standard streams, bounded in memory, time and network, started again after it ends |
| First files and cases | what a new plugin begins with, and the requests it is checked by |

## What bounds a plugin

An operation runs when all of these allow it: the effects its manifest declares, the level of its author, and what the one who asks may do. The three are read when it is asked, so that a right taken back takes the plugin's with it.

A service runs outside the script's context. A person agrees to it once, by its code: another code is another agreement.

## What a program gives

`HostOptions` holds what differs by program: its name (what it keeps with a project is in `.<product>`), how it reads a manifest where it has places of its own, how a request a plugin makes unasked is answered, and where agreements are kept.
