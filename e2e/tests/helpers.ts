import { expect, type BrowserContext, type Page } from '@playwright/test';
import { baseURL } from '../base';

type ServerMessage = {
  ok?: boolean;
  error?: string;
  state?: {
    announcement?: string;
    phase?: string;
    youMayAct?: boolean;
  };
};

function throwSettled(message: ServerMessage): boolean {
  const state = message.state;
  if (message.ok === false || !state || state.phase === 'awaiting_choice') {
    return false;
  }
  return (
    state.phase === 'awaiting_hold' ||
    state.phase === 'finished' ||
    (state.announcement?.includes('for 0') ?? false)
  );
}

export async function openLobby(page: Page): Promise<void> {
  await page.addInitScript(() => {
    const messages: unknown[] = [];
    const view = window as unknown as {
      __npMessages: unknown[];
      __npOpen: boolean;
      __npSocket: WebSocket | null;
    };
    view.__npMessages = messages;
    view.__npOpen = false;
    view.__npSocket = null;
    const Original = window.WebSocket;
    window.WebSocket = class extends Original {
      constructor(url: string | URL, protocols?: string | string[]) {
        super(url, protocols);
        view.__npSocket = this;
        this.addEventListener('open', () => {
          view.__npOpen = true;
        });
        this.addEventListener('message', (event) => {
          try {
            messages.push(JSON.parse(String(event.data)));
          } catch {
            messages.push(event.data);
          }
        });
      }
    };
  });
  await page.goto('/');
  await page.waitForFunction(() => (window as unknown as { __npOpen?: boolean }).__npOpen === true);
  await expect(page.locator('#lobby')).toBeVisible();
  await expect(page.locator('#lobby-error')).toHaveText('');
}

export async function messages(page: Page): Promise<ServerMessage[]> {
  return page.evaluate(() => (window as unknown as { __npMessages: ServerMessage[] }).__npMessages);
}

export async function markMessages(page: Page): Promise<number> {
  return (await messages(page)).length;
}

export async function heardSince(
  page: Page,
  after: number,
  predicate: (message: ServerMessage) => boolean,
): Promise<void> {
  await expect.poll(async () => (await messages(page)).slice(after).some(predicate)).toBe(true);
}

export async function throwAgain(page: Page): Promise<boolean> {
  const after = await markMessages(page);
  await page.locator('#throw').click();
  await heardSince(page, after, throwSettled);
  await expect(page.locator('#table-error')).toHaveText('');
  const settled = (await messages(page)).slice(after).find(throwSettled);
  return settled?.state?.phase === 'awaiting_hold' && settled.state.youMayAct === true;
}

export async function relax(page: Page, selector: string, value?: string): Promise<void> {
  await page.locator(selector).evaluate((element, next) => {
    const input = element as HTMLInputElement;
    input.required = false;
    input.removeAttribute('min');
    input.removeAttribute('max');
    input.removeAttribute('maxlength');
    if (next !== undefined) {
      input.value = next;
    }
  }, value);
}

export async function submit(page: Page, form: string): Promise<void> {
  await page.locator(form).evaluate((element) => {
    (element as HTMLFormElement).requestSubmit();
  });
}

export async function playSolo(page: Page, name: string, dice = '5', rounds = '1'): Promise<void> {
  await page.locator('#solo-name').fill(name);
  await page.locator('#solo-dice').fill(dice);
  await page.locator('#solo-rounds').fill(rounds);
  await page.locator('#solo-form button').click();
  await expect(page.locator('#table')).toBeVisible();
  await expect(page.locator('#round-line')).toHaveText(`Round 1 of ${rounds}. Dice: ${dice}`);
}

export async function createRoom(
  page: Page,
  name: string,
  options: { players?: string; dice?: string; rounds?: string } = {},
): Promise<string> {
  const players = options.players ?? '2';
  const dice = options.dice ?? '5';
  const rounds = options.rounds ?? '1';
  await page.locator('#create-name').fill(name);
  await page.locator('#players').fill(players);
  await page.locator('#dice-count').fill(dice);
  await page.locator('#rounds').fill(rounds);
  await page.locator('#create-form button').click();
  await expect(page.locator('#waiting')).toBeVisible();
  const code = (await page.locator('#room-code').textContent())?.trim() ?? '';
  expect(code).toMatch(/^[ABCDEFGHJKLMNPQRSTUVWXYZ23456789]{4}$/);
  await expect(page.locator('#seat-count')).toHaveText(
    `1 of ${players} seated. Dice ${dice}, ${rounds} rounds.`,
  );
  return code;
}

export async function joinRoom(page: Page, name: string, code: string): Promise<void> {
  await page.locator('#join-name').fill(name);
  await page.locator('#join-code').fill(code);
  await page.locator('#join-form button').click();
  await expect(page.locator('#waiting')).toBeVisible();
  await expect(page.locator('#room-code')).toHaveText(code.toUpperCase());
}

export async function freshPage(browser: import('@playwright/test').Browser): Promise<{
  context: BrowserContext;
  page: Page;
}> {
  const context = await browser.newContext({ baseURL });
  const page = await context.newPage();
  await openLobby(page);
  return { context, page };
}

export async function pageThatMayAct(pages: Page[]): Promise<Page> {
  let actor: Page | undefined;
  await expect
    .poll(
      async () => {
        for (const page of pages) {
          if (await page.locator('#winners').textContent()) {
            return 'finished';
          }
          if (await page.locator('#keep').isVisible()) {
            actor = page;
            return 'acting';
          }
        }
        return 'waiting';
      },
      { timeout: 40_000 },
    )
    .toBe('acting');
  if (!actor) {
    throw new Error('Expected a player to be able to keep or throw.');
  }
  return actor;
}

export async function finishByKeeping(pages: Page[]): Promise<void> {
  const winner = pages[0].locator('#winners');
  const deadline = Date.now() + 70_000;
  while (Date.now() < deadline) {
    if ((await winner.textContent())?.includes('win')) {
      return;
    }
    for (const page of pages) {
      const keep = page.locator('#keep');
      if ((await keep.isVisible()) && (await keep.isEnabled())) {
        await keep.click();
        break;
      }
    }
    await pages[0].waitForTimeout(150);
  }
  throw new Error('The match did not finish.');
}
