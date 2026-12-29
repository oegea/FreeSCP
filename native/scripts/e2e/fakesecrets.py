#!/usr/bin/env python3
"""A Secret Service (org.freedesktop.secrets) that misbehaves on purpose, for the section `keychain` of
e2e-features.sh on Linux. The normal cases run against the real GNOME Keyring; this one is for what a
real one does not do on request.

  fakesecrets.py <bus address> <state file> <mode>

  mute        has the name and never answers
  refuse:N    the Nth password and all later ones are refused; everything else works
  refuse1:N   only the Nth one is refused
  die:N       the service is gone when the Nth password is to be stored
  garble      keeps something else than what it was given
  allow       locked; the user unlocks it when asked
  slow        the same, but the call that shows the question is answered only after the user, 7 s later
  dismiss     locked; the user closes the question
  hidden      locked, and does not say what is in it (KeePassXC); cannot be unlocked
  nodefault   there is no default keyring

The state file holds "label<TAB>secret" of every item, <state file>.log the calls "unlock" / "prompt" / "create".
"""
import os, sys
import dbus, dbus.service, dbus.mainloop.glib
from gi.repository import GLib

ADDRESS, STATE, MODE = sys.argv[1:4]
MODE, _, N = MODE.partition(":"); N = int(N or 0)
ROOT = "/org/freedesktop/secrets"; COLLECTION = ROOT + "/collection/test"
S = "org.freedesktop.Secret."
PROPS = "org.freedesktop.DBus.Properties"
locked = MODE in ("allow", "slow", "dismiss", "hidden")
items, counter, creates = {}, 0, 0


def log(what):
    with open(STATE + ".log", "a") as f:
        f.write(what + "\n")


def save():
    with open(STATE, "w") as f:
        for i in items.values():
            f.write("%s\t%s\n" % (i.label, i.secret.decode()))


def error(name, text):
    e = dbus.DBusException(text); e._dbus_error_name = name
    return e


def path(p):
    return dbus.ObjectPath(p)


def paths(l):
    return dbus.Array([path(p) for p in l], signature="o")


class Item(dbus.service.Object):
    def __init__(self, bus, where, label, attributes, secret):
        super().__init__(bus, where)
        self.where, self.label, self.attributes, self.secret = where, label, attributes, secret

    @dbus.service.method(S + "Item", in_signature="o", out_signature="(oayays)")
    def GetSecret(self, session):
        if locked:
            raise error(S + "Error.IsLocked", "locked")
        return dbus.Struct((path(session), dbus.ByteArray(b""), dbus.ByteArray(self.secret), "text/plain"), signature="oayays")

    @dbus.service.method(S + "Item", out_signature="o")
    def Delete(self):
        del items[self.where]; self.remove_from_connection(); save()
        return path("/")

    @dbus.service.method(PROPS, in_signature="ss", out_signature="v")
    def Get(self, interface, name):
        return dbus.Boolean(locked) if name == "Locked" else self.label


class Collection(dbus.service.Object):
    @dbus.service.method(S + "Collection", in_signature="a{sv}(oayays)b", out_signature="oo")
    def CreateItem(self, properties, secret, replace):
        global counter, creates
        creates += 1; log("create")
        if MODE == "die" and creates >= N:
            os._exit(0)
        if MODE == "refuse" and creates >= N:
            raise error("org.freedesktop.DBus.Error.Failed", "no more")
        if MODE == "refuse1" and creates == N:
            raise error("org.freedesktop.DBus.Error.Failed", "not this one")
        if locked:
            raise error(S + "Error.IsLocked", "locked")
        attributes = dict(properties[S + "Item.Attributes"])
        value = bytes(bytearray(secret[2]))
        if MODE == "garble":
            value = b"garbled"
        for i in items.values():
            if i.attributes == attributes:
                i.secret, i.label = value, str(properties[S + "Item.Label"]); save()
                return path(i.where), path("/")
        counter += 1
        where = "%s/%d" % (COLLECTION, counter)
        items[where] = Item(self.connection, where, str(properties[S + "Item.Label"]), attributes, value); save()
        return path(where), path("/")

    @dbus.service.method(PROPS, in_signature="ss", out_signature="v")
    def Get(self, interface, name):
        return dbus.Boolean(locked) if name == "Locked" else "test"


class Prompt(dbus.service.Object):
    @dbus.service.method(S + "Prompt", in_signature="s", async_callbacks=("done", "fail"))
    def Prompt(self, window, done, fail):
        log("prompt")
        if MODE != "slow":
            done()

        def answer():
            global locked
            if MODE in ("allow", "slow"):
                locked = False
            self.Completed(MODE == "dismiss", dbus.String("", variant_level=1))
            if MODE == "slow":
                done()
        GLib.timeout_add(7000 if MODE == "slow" else 300, answer)

    @dbus.service.method(S + "Prompt")
    def Dismiss(self):
        log("dismiss")

    @dbus.service.signal(S + "Prompt", signature="bv")
    def Completed(self, dismissed, result):
        pass


class Service(dbus.service.Object):
    @dbus.service.method(S + "Service", in_signature="s", out_signature="o", async_callbacks=("done", "fail"))
    def ReadAlias(self, name, done, fail):
        if MODE != "mute":
            done(path("/" if MODE == "nodefault" else COLLECTION))

    @dbus.service.method(S + "Service", in_signature="sv", out_signature="vo")
    def OpenSession(self, algorithm, value):
        return dbus.String("", variant_level=1), path(ROOT + "/session/1")

    @dbus.service.method(S + "Service", in_signature="a{ss}", out_signature="aoao")
    def SearchItems(self, attributes):
        if MODE == "hidden":
            return paths([]), paths([])
        found = [p for p, i in items.items() if all(i.attributes.get(k) == v for k, v in attributes.items())]
        return (paths([]), paths(found)) if locked else (paths(found), paths([]))

    @dbus.service.method(S + "Service", in_signature="ao", out_signature="aoo")
    def Unlock(self, objects):
        log("unlock")
        return paths([]), path(ROOT + "/prompt/1")

    @dbus.service.method(PROPS, in_signature="ss", out_signature="v")
    def Get(self, interface, name):
        return paths([COLLECTION])


dbus.mainloop.glib.DBusGMainLoop(set_as_default=True)
bus = dbus.bus.BusConnection(ADDRESS)
service = Service(bus, ROOT); collection = Collection(bus, COLLECTION); question = Prompt(bus, ROOT + "/prompt/1")
save()
name = dbus.service.BusName("org.freedesktop.secrets", bus)
GLib.MainLoop().run()
