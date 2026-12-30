/* tsort.c - put things in an order where each comes after what it needs
 *
 * SPDX-License-Identifier: 0BSD
 *
 * See http://opengroup.org/onlinepubs/9699919799/utilities/tsort.html
 *
 * Cycles aren't an error, like on BSD: they're reported, and one of the pairs
 * is ignored. Building libraries needs that, with -q.

USE_TSORT(NEWTOY(tsort, ">1q", TOYFLAG_USR|TOYFLAG_BIN))

config TSORT
  bool "tsort"
  default y
  help
    usage: tsort [-q] [FILE]

    Topological sort. Read pairs of names, where the first has to come before
    the second, and print all names in an order that respects this. A pair of
    the same name twice only says that it exists.

    -q	Don't report cycles. One of the pairs in each is ignored.
*/

#define FOR_tsort
#include "toys.h"

struct node {
  char *name;
  long first,         // where the name was first seen
       waiting,       // how many nodes have to come before it
       in, out;       // lists of the pairs it is in, -1 ends them
  char done, seen;
};

struct pair {
  long from, to, nextin, nextout;
  char ignored;
};

static int by_name(struct node *a, struct node *b)
{
  int rc = strcmp(a->name, b->name);

  return rc ? : (a->first>b->first)-(a->first<b->first);
}

static int by_first(struct node *a, struct node *b)
{
  return (a->first>b->first)-(a->first<b->first);
}

// Find a cycle among the nodes that wait for each other, and break it by
// ignoring a pair. Returns the node which that pair kept waiting.
static long break_cycle(struct node *nodes, struct pair *pairs, long start)
{
  long at, begin;
  struct pair *pp;

  // Each node that waits has one before it that waits too, so going back
  // always ends in a circle. Pairs that are done with leave the list.
  for (at = start; !nodes[at].seen; at = pp->from) {
    nodes[at].seen = 1;
    for (;;) {
      pp = pairs+nodes[at].in;
      if (!pp->ignored && !nodes[pp->from].done) break;
      nodes[at].in = pp->nextin;
    }
  }

  // Go around once more to show it
  begin = at;
  if (!FLAG(q)) fprintf(stderr, "tsort: cycle, last needs first:");
  do {
    if (!FLAG(q)) fprintf(stderr, " %s", nodes[at].name);
    at = pairs[nodes[at].in].from;
  } while (at != begin);
  if (!FLAG(q)) fprintf(stderr, "\n");

  for (at = start; nodes[at].seen; at = pairs[nodes[at].in].from)
    nodes[at].seen = 0;
  pairs[nodes[begin].in].ignored = 1;

  return begin;
}

static void do_tsort(int fd, char *name)
{
  off_t len = 0;
  char *data, *s, *end;
  struct node *nodes;
  struct pair *pairs;
  long count = 0, total, ii, jj, *ids, *queue, head = 0, tail = 0, stuck = 0;

  if (!(data = readfd(fd, 0, &len))) return perror_msg_raw(name);

  // Split it into names
  end = data+len;
  for (s = data; s<end; count++) {
    while (s<end && isspace(*s)) s++;
    if (s==end) break;
    while (s<end && !isspace(*s)) s++;
  }
  if (count&1) error_exit("odd number of names");
  if (!count) return;
  nodes = xzalloc(count*sizeof(*nodes));
  for (s = data, ii = 0; ii<count; ii++) {
    while (isspace(*s)) s++;
    nodes[ii].name = s;
    nodes[ii].first = ii;
    while (s<end && !isspace(*s)) s++;
    *s++ = 0;
  }

  // Give each different name a number, in the order they were first seen
  ids = xmalloc(count*sizeof(long));
  qsort(nodes, count, sizeof(*nodes), (void *)by_name);
  for (total = ii = 0; ii<count; ii++) {
    if (!ii || strcmp(nodes[total-1].name, nodes[ii].name))
      nodes[total++] = nodes[ii];
    ids[nodes[ii].first] = nodes[total-1].first;
  }
  qsort(nodes, total, sizeof(*nodes), (void *)by_first);
  queue = xmalloc(count*sizeof(long));
  for (ii = 0; ii<total; ii++) {
    queue[nodes[ii].first] = ii;
    nodes[ii].in = nodes[ii].out = -1;
  }
  for (ii = 0; ii<count; ii++) ids[ii] = queue[ids[ii]];

  // Go backwards, so that the lists are in the order of the input
  count /= 2;
  pairs = xzalloc(count*sizeof(*pairs));
  for (ii = count; ii--;) {
    struct pair *pp = pairs+ii;

    pp->from = ids[2*ii];
    pp->to = ids[2*ii+1];
    if (pp->from == pp->to) continue;
    nodes[pp->to].waiting++;
    pp->nextin = nodes[pp->to].in;
    nodes[pp->to].in = ii;
    pp->nextout = nodes[pp->from].out;
    nodes[pp->from].out = ii;
  }

  // Print what waits for nothing, and see what else that sets free
  for (ii = 0; ii<total; ii++) if (!nodes[ii].waiting) queue[tail++] = ii;
  while (head<total) {
    if (head==tail) {
      while (nodes[stuck].done) stuck++;
      ii = break_cycle(nodes, pairs, stuck);
      if (!--nodes[ii].waiting) queue[tail++] = ii;

      continue;
    }
    ii = queue[head++];
    nodes[ii].done = 1;
    xprintf("%s\n", nodes[ii].name);
    for (jj = nodes[ii].out; jj != -1; jj = pairs[jj].nextout)
      if (!pairs[jj].ignored && !--nodes[pairs[jj].to].waiting)
        queue[tail++] = pairs[jj].to;
  }
}

void tsort_main(void)
{
  loopfiles(toys.optargs, do_tsort);
}
