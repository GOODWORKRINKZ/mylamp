// What the network window and the bottom line say. The lamp tells where it is with short words;
// here they become Russian sentences that also tell what to do next. No imports and no DOM: the
// tests compile this file alone and compare it with the words in the firmware sources.

export type NetworkFacts = {
  networkLink: string;
  networkAddress: string;
  networkProblem: string;
  homeNetwork: string;
  ownNetwork: string;
};

export type NetworkChoice = {
  mode: "ap" | "client";
  accessPointName: string;
  clientSsid: string;
};

const lampByName = "http://mylamp.local";
const lampInOwnNetwork = "http://192.168.4.1";
const ownNetworkPassword = "12345678";

const errorTexts: Record<string, string> = {
  "invalid-mode": "Лампа не поняла, какую сеть ей выбрать. Обнови страницу и попробуй ещё раз.",
  "network-name-required": "Впиши имя домашней сети.",
  "network-name-too-long": "Имя сети слишком длинное: помещается 32 латинские буквы или 16 русских.",
  "password-too-short": "Пароль Wi‑Fi не бывает короче 8 знаков.",
  "password-too-long": "Пароль слишком длинный: помещается 64 знака.",
  "lamp-silent": "Лампа не отвечает. Проверь, что она включена и в той же сети.",
};

export function explainNetworkError(code: string): string {
  const [, status] = /^lamp-http-(\d+)$/.exec(code) ?? [];
  if (status) {
    return `Лампа ответила ошибкой ${status}. Обнови страницу и попробуй ещё раз.`;
  }
  return errorTexts[code] ?? `Неизвестная ошибка: ${code}.`;
}

// What the choice of a network means, before it is made.
export function describeMode(mode: NetworkChoice["mode"]): string {
  if (mode === "ap") {
    return `Лампа раздаёт свою сеть, пароль от неё ${ownNetworkPassword}. Интернета в ней нет, поэтому часы и прошивки с GitHub работать не будут.`;
  }
  return "Лампа ловит только Wi‑Fi 2,4 ГГц. Если в домашнюю сеть не попасть, она поднимет свою, и до неё всё равно можно будет достучаться.";
}

function describeProblem(facts: NetworkFacts): string {
  switch (facts.networkProblem) {
    case "network-not-found":
      return `Сети «${facts.homeNetwork}» не видно. Проверь имя и роутер: лампа ловит только Wi‑Fi 2,4 ГГц.`;
    case "password-rejected":
      return `Сеть «${facts.homeNetwork}» лампу не пустила. Скорее всего, пароль не тот, но так бывает и при слабом сигнале.`;
    default:
      return `В сеть «${facts.homeNetwork}» войти не получилось. Попробуй поставить лампу поближе к роутеру.`;
  }
}

export function describeNetwork(facts: NetworkFacts): string {
  switch (facts.networkLink) {
    case "online": {
      const whereabouts = `Лампа в сети «${facts.homeNetwork}», её адрес http://${facts.networkAddress} или ${lampByName}.`;
      return facts.ownNetwork
        ? `${whereabouts} Если ты сейчас в её собственной сети «${facts.ownNetwork}», перейди в «${facts.homeNetwork}»: своя через минуту выключится.`
        : whereabouts;
    }
    case "connecting":
      return `Лампа подключается к сети «${facts.homeNetwork}»…`;
    case "fallback":
      return `${describeProblem(facts)} Пока лампа раздаёт свою сеть «${facts.ownNetwork}» и время от времени пробует снова.`;
    case "access-point":
      return `Лампа раздаёт свою сеть «${facts.ownNetwork}», её адрес там ${lampInOwnNetwork}.`;
    default:
      return "Лампа не сказала, в какой она сети.";
  }
}

// The same for the narrow line at the bottom of the page.
export function describeNetworkLine(facts: NetworkFacts): string {
  switch (facts.networkLink) {
    case "online":
      return facts.networkAddress;
    case "connecting":
      return `подключаюсь к ${facts.homeNetwork}…`;
    case "fallback":
      return `своя сеть ${facts.ownNetwork}, в ${facts.homeNetwork} не попасть`;
    case "access-point":
      return `своя сеть ${facts.ownNetwork}`;
    default:
      return "-";
  }
}

// The lamp has gone to another network and the page has not.
export function describeDeparture(choice: NetworkChoice): string {
  if (choice.mode === "ap") {
    return `Лампа теперь раздаёт свою сеть «${choice.accessPointName}». Подключись к ней, пароль ${ownNetworkPassword}, и открой ${lampInOwnNetwork}.`;
  }
  return (
    `Лампа уходит в сеть «${choice.clientSsid}». Перейди туда и открой ${lampByName}. ` +
    `Если через минуту её там нет, подключись к её собственной сети «${choice.accessPointName}», пароль ${ownNetworkPassword}, и открой ${lampInOwnNetwork}.`
  );
}

// Whether the lamp is through with the change it was asked for, well or badly.
export function isSettled(facts: NetworkFacts, choice: NetworkChoice): boolean {
  if (choice.mode === "ap") {
    return facts.networkLink === "access-point";
  }
  const tried = facts.networkLink === "online" || facts.networkLink === "fallback";
  return tried && facts.homeNetwork === choice.clientSsid;
}
