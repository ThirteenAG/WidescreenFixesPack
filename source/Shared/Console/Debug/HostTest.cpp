#include "Stories.hpp"
#include <cassert>
#include <cstdio>
#ifdef ASI_OVERLAY
#include <overlay/Debug.hpp>
#endif

int main()
{
    using namespace emu_debug;
    auto& link = WFPDebugLink;
    assert(valid(link));
    setup("Test", true);
    assert(!input(true, 16));
    Matrix camera{{{-1, 0, 0}, 123}, {{0, 0, 1}, 42}, {{0, 1, 0}, 111}, {{2, 4, 6}, 22}};
    Matrix player = camera;
    view(camera, uintptr_t(&player));
    Guest snapshotData;
    assert(snapshot(link.guestSequence, link.guest, snapshotData));
    assert(snapshotData.player.y == 4 && snapshotData.view.right.x == -1);
    assert(snapshotData.count == 10 && snapshotData.frame == 1);
    Host h{};
    h.generation = snapshotData.generation;
    h.flags = Flying | Block;
    h.view = snapshotData.view;
    h.view.position.x += 3;
    h.heartbeat = 1;
    for (Word i = 0; i < depth; ++i) assert(push(h, link.read, {i, float(i), {}}));
    assert(!push(h, link.read, {}));
    begin(link.hostSequence);
    link.host = h;
    assert(!input(true, 16));
    finish(link.hostSequence);
    assert(input(true, 16));
    view(camera, uintptr_t(&player));
    assert(camera.position.v.x == 5 && camera.position.pad == 22 && camera.right.pad == 123);
    Word count{};
    receiver.drain(link, [&](Command c) { assert(c.id == count++); });
    assert(count == depth && push(h, link.read, {Move, 0, {1, 2, 3}}));
    receiver.drain(link, [](Command) { assert(false); });
    assert(input(true, 499));
    assert(!input(true, 1));
    assert(!input(true, 16, true));
    assert(link.guest.generation != h.generation);
    assert(!input(true, 16));
    h.generation = link.guest.generation;
    h.write = link.read;
    h.heartbeat++;
    begin(link.hostSequence);
    link.host = h;
    finish(link.hostSequence);
    assert(input(true, 16));
    assert(!input(false, 16));
    assert(!link.guest.frame && !link.guest.havePlayer);
    assert(!pointValid({1.e8f, 0, 0}));
    link.abi++;
    assert(!valid(link));
#ifdef ASI_OVERLAY
    using Camera = asi_debug::FreeCamera;
    Camera::UseOwnMouse();
    asi_debug::Vector eye{2, 4, 6}, forward{0, 1, 0}, up{0, 0, 1};
    assert(!Camera::Update(.016f, eye, forward, up));
    Camera::Set(true);
    assert(Camera::Update(.016f, eye, forward, up));
    assert(eye.x == 2 && eye.y == 4 && eye.z == 6);
    Camera::AddMouse(100, 25);
    Camera::Update(.016f, eye, forward, up);
    assert(forward.x > 0 && forward.z < 0);
    assert(std::abs(forward.Dot(up)) < .0001f && std::abs(up.Length() - 1) < .0001f);
    Camera::Set(false);
    assert(!Camera::BlocksGameInput());
#endif
    std::puts("Shared block, camera override, row table, command ring, reset and heartbeat passed");
}

