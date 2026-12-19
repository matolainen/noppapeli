import { expect, test } from '@playwright/test';
import { finishByKeeping, heardSince, markMessages, openLobby, pageThatMayAct, playSolo, throwAgain } from './helpers';

test.beforeEach(async ({ page }) => {
  await openLobby(page);
});

test('starts a solo match and shows the computer on the scoreboard', async ({ page }) => {
  await page.locator('#solo-name').fill('  Ada  ');
  await page.locator('#solo-dice').fill('6');
  await page.locator('#solo-rounds').fill('2');
  await page.locator('#solo-form button').click();

  await expect(page.locator('#table')).toBeVisible();
  await expect(page.locator('#lobby')).toBeHidden();
  await expect(page.locator('#round-line')).toHaveText('Round 1 of 2. Dice: 6');
  await expect(page.locator('#scoreboard')).toContainText('Ada: 0');
  await expect(page.locator('#scoreboard')).toContainText('Computer: 0');
  await expect(page.locator('#running')).toHaveText('Running total: 0');
  await expect(page.locator('#again')).toBeHidden();
  await expect(page.locator('#scoreboard li.current')).toHaveCount(1);
});

test('draws each die from its face and lets the player set scoring dice aside', async ({ page }) => {
  await playSolo(page, 'Ada', '5', '15');
  const actor = await pageThatMayAct([page]);
  await expect(actor.locator('#turn-line')).toHaveText("Ada's turn.");
  await expect(actor.locator('#roll-points')).toContainText('Scoring dice are worth');
  await expect(actor.locator('#dice .die')).toHaveCount(5);

  const dice = actor.locator('#dice .die');
  const count = await dice.count();
  for (let index = 0; index < count; index += 1) {
    const die = dice.nth(index);
    const face = Number(await die.getAttribute('aria-label'));
    await expect(die.locator('.pip:not(.off)')).toHaveCount(face);
  }

  const scoring = actor.locator('#dice .die.scoring');
  const scoringCount = await scoring.count();
  expect(scoringCount).toBeGreaterThan(0);
  await expect(scoring.first()).toHaveAttribute('aria-pressed', 'true');
  await scoring.first().click();
  await expect(scoring.first()).toHaveAttribute('aria-pressed', 'false');
  if (scoringCount === 1) {
    await expect(actor.locator('#keep')).toBeDisabled();
    await expect(actor.locator('#throw')).toBeDisabled();
  }
  await scoring.first().click();
  await expect(actor.locator('#keep')).toBeEnabled();
  await expect(actor.locator('#throw')).toBeEnabled();
});

test('rejects a hold that includes a die outside the score', async ({ page }) => {
  await playSolo(page, 'Ada', '5', '15');
  let actor = await pageThatMayAct([page]);
  for (let attempt = 0; attempt < 6; attempt += 1) {
    const plain = actor.locator('#dice .die:not(.scoring)');
    if ((await plain.count()) > 0) {
      await plain.first().click();
      await expect(plain.first()).toHaveAttribute('aria-pressed', 'true');
      await actor.locator('#keep').click();
      await expect(actor.locator('#table-error')).toHaveText('Every die you keep has to be part of the score.');
      await expect(actor.locator('#keep')).toBeEnabled();
      return;
    }
    const stillHerTurn = await throwAgain(actor);
    actor = stillHerTurn ? actor : await pageThatMayAct([page]);
  }
  throw new Error('Every roll scored with all of its dice, so the illegal hold could not be tried.');
});

test('throws again and then keeps the points', async ({ page }) => {
  await playSolo(page, 'Ada', '5', '15');
  for (let attempt = 0; attempt < 8; attempt += 1) {
    const actor = await pageThatMayAct([page]);
    const stillHerTurn = await throwAgain(actor);
    if (!stillHerTurn) {
      continue;
    }
    const afterKeep = await markMessages(actor);
    await actor.locator('#keep').click();
    await heardSince(actor, afterKeep, (message) => message.state?.announcement?.includes('Ada keeps ') === true);
    await expect(actor.locator('#scoreboard')).toContainText(/Ada: [1-9]/);
    return;
  }
  throw new Error('Ada did not get a scoring roll after throwing again.');
});

test('plays a round to the end and returns to the lobby', async ({ page }) => {
  await playSolo(page, 'Ada');
  await finishByKeeping([page]);
  await expect(page.locator('#winners')).toHaveText(
    /^(Ada|Computer) wins with \d+\.$|^Ada and Computer share the win with \d+\.$/,
  );
  await expect(page.locator('#keep')).toBeHidden();
  await expect(page.locator('#again')).toBeVisible();
  await expect(page.locator('#scoreboard li.current')).toHaveCount(0);

  await page.locator('#again').click();
  await expect(page.locator('#lobby')).toBeVisible();
  await expect(page.locator('#table')).toBeHidden();
  await expect.poll(() => page.evaluate(() => sessionStorage.getItem('np-code'))).toBeNull();
  await expect.poll(() => page.evaluate(() => sessionStorage.getItem('np-token'))).toBeNull();
});

test('rejoins the same solo match after a reload', async ({ page }) => {
  await playSolo(page, 'Ada');
  await page.reload();
  await page.waitForFunction(() => (window as unknown as { __npOpen?: boolean }).__npOpen === true);
  await expect(page.locator('#table')).toBeVisible();
  await expect(page.locator('#scoreboard')).toContainText('Ada: 0');
  await expect(page.locator('#scoreboard')).toContainText('Computer:');
  await expect(page.locator('#lobby-error')).toHaveText('');
});
