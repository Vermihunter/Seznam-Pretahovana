"""Play both revisions from each four-stone opening twice, reversing their seats."""
import argparse
import csv
from functools import partial
import random
import subprocess
import sys
from concurrent.futures import ThreadPoolExecutor
from contextlib import ExitStack
from pathlib import Path

CELLS = [(q, r) for r in range(-3, 4) for q in range(-3, 4) if abs(q + r) <= 3]
DIRECTIONS = ((1, 0), (0, 1), (-1, 1), (-1, 0), (0, -1), (1, -1))
NEIGHBORS = [
    [CELLS.index((q + dq, r + dr)) for dq, dr in DIRECTIONS if (q + dq, r + dr) in CELLS]
    for q, r in CELLS
]


def play(board, hole, side):
    if not 0 <= hole < 37 or board[hole] != '.':
        raise ValueError(f'Illegal move {hole}')
    enemy = 'o' if side == 'x' else 'x'
    after = list(board)
    after[hole] = side
    for target in NEIGHBORS[hole]:
        if board[target] == enemy and sum(board[n] == side for n in NEIGHBORS[target]) >= 2:
            after[target] = side
    return ''.join(after)


def pair(old, new, nodes, milliseconds, seed):
    setup = ['.'] * 37
    for i, hole in enumerate(random.Random(seed).sample(range(37), 4)):
        setup[hole] = 'xo'[i % 2]
    opening = ''.join(setup)
    rows = []
    with ExitStack() as stack:
        engines = []
        for binary in (old, new):
            proc = stack.enter_context(subprocess.Popen([binary.resolve()], stdin=subprocess.PIPE,
                                                        stdout=subprocess.PIPE, text=True))
            stack.callback(proc.stdin.close)
            engines.append(proc)
        for new_side in ('x', 'o'):
            board, moves = opening, []
            timeout = None
            for ply in range(4, 37):
                side = 'xo'[ply % 2]
                engine = engines[int(side == new_side)]
                engine.stdin.write(f'{board} {nodes} {milliseconds}\n')
                engine.stdin.flush()
                response = engine.stdout.readline().split()
                if response == ['timeout']:
                    timeout = side
                    break
                h, reported = response
                board = play(board, int(h), side)
                if board != reported:
                    raise ValueError(f'Board disagreement on seed {seed}, ply {ply}')
                moves.append(h)
            old_side = 'o' if new_side == 'x' else 'x'
            new_stones = 0 if timeout == new_side else board.count(new_side)
            old_stones = 0 if timeout == old_side else board.count(old_side)
            timed_out = '' if timeout is None else ('release' if timeout == new_side else 'previous')
            rows.append((seed, opening, 'first' if new_side == 'x' else 'second',
                         nodes, milliseconds, new_stones, old_stones, timed_out, ' '.join(moves)))
    return rows


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('old', type=Path)
    parser.add_argument('new', type=Path)
    budget = parser.add_mutually_exclusive_group()
    budget.add_argument('--nodes', type=int)
    budget.add_argument('--ms', type=int)
    parser.add_argument('--jobs', type=int, default=1)
    args = parser.parse_args()
    if any(n is not None and n < 1 for n in (args.jobs, args.ms, args.nodes)):
        parser.error('Budgets and worker counts must be positive')
    nodes = 0 if args.ms else (args.nodes or 250000)
    seeds = range(6722000, 6722016) if args.ms else range(6721300, 6721364)
    writer = csv.writer(sys.stdout, lineterminator='\n')
    writer.writerow(['seed', 'opening', 'release_side', 'nodes_per_move', 'ms_per_move',
                     'release_stones', 'previous_stones', 'timed_out', 'moves'])
    with ThreadPoolExecutor(args.jobs) as pool:
        play_pair = partial(pair, args.old, args.new, nodes, args.ms or 0)
        for rows in pool.map(play_pair, seeds):
            writer.writerows(rows)
