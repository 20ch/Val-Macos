// The 3D image of the frame.
#include "app/app.h"

void App::renderWorld(bool advance) {
    const Light light;
    const Camera& view = viewCamera();
    if (level.hasMap) {
        scene.draw(renderer, view, light);
        if (!level.glass.empty()) glass.draw(renderer, view, level.map.sun);
        if (level.sign) sign.draw(renderer, view, light.exposure, float(time));
        if (level.arena) renderer.draw(level.blocks, view, light, &level.map.sun);
    }
    else if (rhythm) rhythm->draw(renderer, view, light.exposure);
    else {
        renderer.draw(level.blocks, view, light);
        sign.draw(renderer, view, light.exposure, float(time));
    }
    if (level.isSelect && stage) stage->draw(renderer, view, light, level.map.sun, level.air.at({0, 0, 120}), scene.reflection(), time);
    botRenderer.highlight.on = settings.outline > 0;
    botRenderer.highlight.color = int(settings.outlineColor);
    botRenderer.highlight.allies = spikeMatch ? SpikeMatch::kAllies : 0;
    const Vec3& sun = level.map.sun;
    // with the skin, the buddy and all
    botRenderer.ownGun = bots.fallen && weapon.ready() && weapon.name() == gunName(bots.fallen->gun);
    botRenderer.unseen = squad.inside ? squad.who : -1;
    // the built-in rooms reflect what the weapons do
    ID3D11ShaderResourceView* reflection = level.hasMap ? scene.reflection() : weapon.reflection();
    if (botsActive())
        botRenderer.draw(renderer, bots, drawAlpha, view, light, level.world(), sun, level.hasSun(), level.air, reflection, advance ? dt : 0.f);
    if (level.hasMap) scene.drawClear(renderer);
    const Vec3 air = level.air.at(view.eye - Vec3{0, 0, AirLight::kBelowEyes});
    impacts.draw(renderer, view, light, air, sunVisible, sun, reflection, advance ? dt : 0.f);
    const SpikeView::Frame spikeFrame{view, light, air, sunVisible, sun, reflection, advance ? dt : 0.f};
    const SpikeView::Frame inHands{camera, light, air, sunVisible, sun, reflection, advance ? dt : 0.f, settings.leftHanded > 0};
    spikeView.draw(renderer, spikeFrame);
    if (botRenderer.hand && botsActive()) {
        Weapon::Display d;
        d.held = &*botRenderer.hand;
        weapon.display(renderer, view, light, air, sun, d, advance ? dt : 0.f);
    }
    drawFinisher(spikeFrame);
    if (usesAbilities()) abilityView.draw(renderer, spikeFrame, *abilities, shown.pos);
    const bool isShielded = alive && brawl && brawl->isShielded(Deathmatch::kPlayer);
    weapon.coat = knife.coat = isShielded ? botRenderer.coat() : Coat{};
    const bool plants = defuse.since >= 0 && defuse.plants;
    if (plants && weapon.hands && spikeView.isReady() && !bots.fallen) spikeView.drawPlanting(renderer, inHands, *weapon.hands, defuse.since);
    else if (defuse.since >= 0 && !plants && weapon.hands && spikeView.isReady() && !editor && !bots.fallen)
        spikeView.drawHands(renderer, inHands, *weapon.hands, defuse.since, defuse.leaves,
            spikeHere() ? spikeHere()->progress() : 0);
    else if (abilityInHand() && abilityView.isReady() && weapon.hands && !bots.fallen)
        abilityView.drawHands(renderer, inHands, *weapon.hands, *abilities,
            handsPace, slowly || player.height < settings.mov.height - 1, player.onGround);
    else if (!plants && !editor && !bots.fallen && !level.isMenu) (hand == 2 ? knife : weapon).draw(renderer, view, light, air, sunVisible, sun);
    if (squad.inside && theirs.ready) theirs.weapon.draw(renderer, view, light, air, sunVisible, sun);
    if (usesAbilities() && !bots.fallen) abilityView.drawOver(renderer, spikeFrame);
    renderShowcase(light.exposure);
    const bool raw = Scene::study() > 0 && Scene::study() < 10;
    // Bloom is off, as on VALORANT's low graphics, until it is asked for. The space of the rhythm mode, which is ours, always has it, and not in front of the video.
    const float bloom = rhythm ? (rhythm->showsVideo() ? 0.f : light.bloom) : settings.bloom > 0 && level.hasMap ? light.bloom * .6f : 0.f;
    const auto finish = raw ? Renderer::Finish::Raw : rhythm && !ui.menuOpen ? Renderer::Finish::Soft : Renderer::Finish::Game;
    renderer.close(light.exposure, finish, test.on && test.bloom >= 0 ? test.bloom : bloom);
    if (!editor && !level.isMenu && showsBanner()) banner.draw(renderer.ctx(), renderer.screenWidth(), renderer.screenHeight(), now());
}
