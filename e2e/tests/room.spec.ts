import { expect, test } from '@playwright/test';
import { createRoom, finishByKeeping, freshPage, joinRoom, openLobby, pageThatMayAct } from './helpers';

test('fills the room, starts, and plays both seats', async ({ page, browser }) => {
  await openLobby(page);
  const code = await createRoom(page, 'Host', { players: '2', dice: '5', rounds: '1' });
  await expect(page.locator('#seat-list')).toHaveText('Host');
  await expect(page.locator('#start')).toBeVisible();
  await expect(page.locator('#start')).toBeDisabled();

  await page.locator('#start').evaluate((button) => {
    const start = button as HTMLButtonElement;
    start.disabled = false;
    start.click();
  });
  await expect(page.locator('#wait-error')).toHaveText('The room is not full.');

  const guest = await freshPage(browser);
  await joinRoom(guest.page, 'Guest', code.toLowerCase());
  await expect(page.locator('#seat-count')).toHaveText('2 of 2 seated. Dice 5, 1 rounds.');
  await expect(page.locator('#seat-list')).toContainText('Host');
  await expect(page.locator('#seat-list')).toContainText('Guest');
  await expect(page.locator('#start')).toBeEnabled();
  await expect(guest.page.locator('#start')).toBeHidden();

  await guest.page.locator('#start').evaluate((button) => {
    (button as HTMLButtonElement).click();
  });
  await expect(guest.page.locator('#wait-error')).toHaveText('Only the host can start.');

  await page.locator('#start').click();
  await expect(page.locator('#table')).toBeVisible();
  await expect(guest.page.locator('#table')).toBeVisible();
  await expect(page.locator('#round-line')).toHaveText('Round 1 of 1. Dice: 5');
  await expect(guest.page.locator('#scoreboard')).toContainText('Host: 0');
  await expect(guest.page.locator('#scoreboard')).toContainText('Guest: 0');

  const actor = await pageThatMayAct([page, guest.page]);
  const spectator = actor === page ? guest.page : page;
  await expect(spectator.locator('#keep')).toBeHidden();
  await expect(actor.locator('#turn-line')).toContainText("'s turn.");

  await finishByKeeping([page, guest.page]);
  await expect(page.locator('#winners')).toHaveText(
    /^(Host|Guest) wins with \d+\.$|^Host and Guest share the win with \d+\.$/,
  );
  await expect(guest.page.locator('#winners')).toHaveText(await page.locator('#winners').innerText());
  await guest.context.close();
});

test('refuses a duplicate name, a full room, and a game that already started', async ({ page, browser }) => {
  await openLobby(page);
  const code = await createRoom(page, 'Host');

  const duplicate = await freshPage(browser);
  await duplicate.page.locator('#join-name').fill(' Host ');
  await duplicate.page.locator('#join-code').fill(`  ${code.toLowerCase()}  `);
  await duplicate.page.locator('#join-form button').click();
  await expect(duplicate.page.locator('#lobby-error')).toHaveText('That name is already in the room.');
  await expect(duplicate.page.locator('#waiting')).toBeHidden();

  const guest = await freshPage(browser);
  await joinRoom(guest.page, 'Guest', code);
  await expect(page.locator('#seat-count')).toContainText('2 of 2 seated');

  const extra = await freshPage(browser);
  await extra.page.locator('#join-name').fill('Extra');
  await extra.page.locator('#join-code').fill(code);
  await extra.page.locator('#join-form button').click();
  await expect(extra.page.locator('#lobby-error')).toHaveText('The room is full.');

  await page.locator('#start').click();
  await expect(page.locator('#table')).toBeVisible();

  const late = await freshPage(browser);
  await late.page.locator('#join-name').fill('Late');
  await late.page.locator('#join-code').fill(code);
  await late.page.locator('#join-form button').click();
  await expect(late.page.locator('#lobby-error')).toHaveText('The game has already started.');

  await duplicate.context.close();
  await guest.context.close();
  await extra.context.close();
  await late.context.close();
});

test('gives the host seat to the next player when the host leaves the lobby', async ({ page, browser }) => {
  await openLobby(page);
  const code = await createRoom(page, 'Host', { players: '3' });
  const guest = await freshPage(browser);
  await joinRoom(guest.page, 'Guest', code);
  await expect(guest.page.locator('#seat-count')).toContainText('2 of 3 seated');
  await expect(guest.page.locator('#start')).toBeHidden();

  await page.close();
  await expect(guest.page.locator('#seat-list')).toHaveText('Guest');
  await expect(guest.page.locator('#seat-count')).toHaveText('1 of 3 seated. Dice 5, 1 rounds.');
  await expect(guest.page.locator('#start')).toBeVisible();
  await expect(guest.page.locator('#start')).toBeDisabled();
  await guest.context.close();
});

test('marks a player away and lets them return', async ({ page, browser }) => {
  await openLobby(page);
  const code = await createRoom(page, 'Host');
  const guest = await freshPage(browser);
  await joinRoom(guest.page, 'Guest', code);
  await page.locator('#start').click();
  await expect(guest.page.locator('#table')).toBeVisible();

  const saved = await page.evaluate(() => ({
    code: sessionStorage.getItem('np-code') ?? '',
    token: sessionStorage.getItem('np-token') ?? '',
  }));
  expect(saved.token).not.toBe('');
  await page.close();
  await expect(guest.page.locator('#scoreboard li.away')).toContainText('Host');
  const turn = await guest.page.locator('#turn-line').textContent();
  if (turn?.startsWith('Host')) {
    expect(turn).toBe("Host's turn. Waiting for them to return.");
  }

  const returned = await freshPage(browser);
  await returned.page.evaluate(
    ({ room, token }) => {
      sessionStorage.setItem('np-code', room);
      sessionStorage.setItem('np-token', token);
    },
    { room: saved.code, token: saved.token },
  );
  await returned.page.reload();
  await returned.page.waitForFunction(() => (window as unknown as { __npOpen?: boolean }).__npOpen === true);
  await expect(returned.page.locator('#table')).toBeVisible();
  await expect(returned.page.locator('#scoreboard')).toContainText('Host:');
  await expect(guest.page.locator('#scoreboard li.away')).toHaveCount(0);

  await guest.context.close();
  await returned.context.close();
});
