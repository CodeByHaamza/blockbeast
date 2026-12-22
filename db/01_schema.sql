-- BlockBeast : schéma PostgreSQL.
-- La base est la seule source de vérité : le serveur ne garde en mémoire que
-- les joueurs connectés et les demandes en attente.

CREATE TYPE rarity AS ENUM ('commun', 'peu_commun', 'rare', 'epique', 'legendaire', 'mythique', 'forgee');
CREATE TYPE family AS ENUM ('crocs', 'cornes', 'ecailles', 'ailes');

CREATE TABLE players (
    player_id     integer     GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    username      varchar(16) NOT NULL,
    password_hash text        NOT NULL,
    is_bot        boolean     NOT NULL DEFAULT false,
    wins          integer     NOT NULL DEFAULT 0 CHECK (wins >= 0),
    losses        integer     NOT NULL DEFAULT 0 CHECK (losses >= 0),
    boosters      integer     NOT NULL DEFAULT 0 CHECK (boosters >= 0),
    -- Dernier booster offert par le temps qui passe.
    recharged_at  timestamptz NOT NULL DEFAULT now(),
    created_at    timestamptz NOT NULL DEFAULT now()
);
-- « Lucas » et « lucas » étaient deux comptes : l'unicité ignore la casse.
CREATE UNIQUE INDEX players_username_key ON players (lower(username));

CREATE TABLE base_cards (
    base_card_id text     PRIMARY KEY,
    name         text     NOT NULL,
    atk          smallint NOT NULL CHECK (atk > 0),
    def          smallint NOT NULL CHECK (def > 0),
    hp_max       smallint NOT NULL CHECK (hp_max > 0),
    speed        smallint NOT NULL CHECK (speed BETWEEN 1 AND 100),
    rarity       rarity   NOT NULL,
    family       family   NOT NULL,
    description  text     NOT NULL DEFAULT ''
);

-- Un exemplaire possédé : soit un tirage du catalogue, soit une carte forgée.
CREATE TABLE cards (
    card_id         integer     GENERATED ALWAYS AS IDENTITY PRIMARY KEY,
    base_card_id    text        REFERENCES base_cards,
    -- NULL : carte recyclée. La ligne reste, car des blocs la citent.
    owner_player_id integer     REFERENCES players,
    in_deck         boolean     NOT NULL DEFAULT false,
    created_at      timestamptz NOT NULL DEFAULT now()
);
CREATE INDEX cards_owner_idx ON cards (owner_player_id);

CREATE TABLE forged_cards (
    card_id           integer  PRIMARY KEY REFERENCES cards ON DELETE CASCADE,
    creator_player_id integer  NOT NULL REFERENCES players,
    name              text     NOT NULL,
    atk               smallint NOT NULL CHECK (atk > 0),
    def               smallint NOT NULL CHECK (def > 0),
    hp_max            smallint NOT NULL CHECK (hp_max > 0),
    speed             smallint NOT NULL CHECK (speed BETWEEN 1 AND 100),
    family            family   NOT NULL
);

-- Les deux sortes de cartes, vues de la même façon.
CREATE VIEW card_details AS
SELECT c.card_id, c.base_card_id, c.owner_player_id, c.in_deck,
       COALESCE(f.name, b.name)                 AS name,
       COALESCE(f.atk, b.atk)                   AS atk,
       COALESCE(f.def, b.def)                   AS def,
       COALESCE(f.hp_max, b.hp_max)             AS hp_max,
       COALESCE(f.speed, b.speed)               AS speed,
       COALESCE(b.rarity, 'forgee'::rarity)     AS rarity,
       COALESCE(f.family, b.family)             AS family,
       COALESCE(b.description, 'Forgée par un joueur.') AS description
FROM cards c
LEFT JOIN base_cards b USING (base_card_id)
LEFT JOIN forged_cards f USING (card_id);

CREATE TABLE blocks (
    block_id        integer  PRIMARY KEY CHECK (block_id >= 0),
    ts              bigint   NOT NULL,
    prev_hash       char(64) NOT NULL UNIQUE,
    nonce           bigint   NOT NULL,
    hash            char(64) NOT NULL UNIQUE,
    actor_player_id integer  REFERENCES players,
    payload         text     NOT NULL
);

CREATE TABLE action_create_card (
    card_id         integer PRIMARY KEY REFERENCES cards,
    block_id        integer NOT NULL REFERENCES blocks,
    owner_player_id integer NOT NULL REFERENCES players
);

CREATE TABLE action_exchange (
    block_id       integer PRIMARY KEY REFERENCES blocks,
    from_player_id integer NOT NULL REFERENCES players,
    to_player_id   integer NOT NULL REFERENCES players,
    card_from_id   integer NOT NULL REFERENCES cards,
    card_to_id     integer NOT NULL REFERENCES cards
);

CREATE TABLE action_combat (
    block_id           integer PRIMARY KEY REFERENCES blocks,
    attacker_player_id integer NOT NULL REFERENCES players,
    defender_player_id integer NOT NULL REFERENCES players,
    winner_player_id   integer NOT NULL REFERENCES players,
    rounds             integer NOT NULL CHECK (rounds > 0),
    -- Le déroulé complet : c'est lui que le client rejoue à l'écran.
    battle_log         jsonb   NOT NULL,
    CHECK (attacker_player_id <> defender_player_id),
    CHECK (winner_player_id IN (attacker_player_id, defender_player_id))
);
CREATE INDEX action_combat_attacker_idx ON action_combat (attacker_player_id);
CREATE INDEX action_combat_defender_idx ON action_combat (defender_player_id);
