/* SPDX-License-Identifier: 0BSD */
/* groupadd, groupdel, groupmod, groupshow and groupnext */
#include <stdlib.h>
#include <string.h>

#include "pw.h"

static void
show(const struct request *r, const struct team *t)
{
	if (!r->pretty) {
		printf("%s\n", team_line(t));
		return;
	}
	printf("Group Name: %-17s #%u\n   Members: ", t->name, t->gid);
	for (size_t i = 0; i < t->members; i++)
		printf("%s%s", i ? "," : "", t->member[i]);
	printf("\n\n");
}

static struct team *
find(const struct people *all, const struct request *r)
{
	const char *id = r->who ? r->who : r->id;
	struct team *t;
	uint32_t gid;

	if (r->name)
		t = team_by_name(all, r->name);
	else if (r->who)
		t = team_any(all, r->who);
	else if (!id)
		fail(EX_DATAERR, "which group? Give its name or its ID");
	else if (!number_read(id, &gid))
		fail(EX_USAGE, "%s: -g needs a number", id);
	else
		t = team_by_id(all, gid);
	if (!t && !(r->act == SHOW && r->force))
		fail(EX_DATAERR, "%s: there's no such group", r->name ?
		    r->name : id);
	return t;
}

static uint32_t
id_for(const struct people *all, const struct request *r)
{
	const struct team *t;
	uint32_t gid;

	if (!number_read(r->id, &gid) || gid == (uint32_t)-1)
		fail(EX_USAGE, "%s: this can't be an ID", r->id);
	if ((t = team_by_id(all, gid)) && !r->same_id)
		fail(EX_DATAERR, "%s has the ID %u already", t->name, gid);
	return gid;
}

uint32_t
next_gid(const struct people *all, const struct conf *c)
{
	uint32_t n = c->min_gid;

	if (!c->reuse_gids) {
		for (size_t i = 0; i < all->teams; i++)
			if (all->team[i].gid > n && all->team[i].gid <=
			    c->max_gid)
				n = all->team[i].gid;
		if (n++ < c->max_gid)
			return n;
		n = c->min_gid;
	}
	for (; n <= c->max_gid && n >= c->min_gid; n++)
		if (!team_by_id(all, n))
			return n;
	fail(EX_SOFTWARE, "all the IDs for groups from %u to %u are taken",
	    c->min_gid, c->max_gid);
}

static void
set_members(const struct people *all, const struct request *r, struct team *t)
{
	char *list, *w;

	if (r->members) {
		/* Everyone has to be there before anything changes. */
		t->changed |= t->members > 0;
		t->members = 0;
	}
	for (list = r->fewer ? text("%s", r->fewer) : NULL; (w = word(&list));) {
		const struct user *u = user_any(all, w);

		/* Someone who's gone can still be in it. */
		team_leave(t, u ? u->p.name : w);
	}
	for (int i = 0; i < 2; i++) {
		const char *from = i ? r->more : r->members;

		for (list = from ? text("%s", from) : NULL; (w = word(&list));) {
			const struct user *u = user_any(all, w);

			if (!u)
				fail(EX_NOUSER, "%s: there's no such user", w);
			team_join(t, u->p.name);
		}
	}
}

static void
set_password(const struct request *r, struct team *t)
{
	const char *shown = NULL;
	char *new;

	if (!r->password && !r->stored)
		return;
	new = password_from(r, "no", t->name, &shown);
	t->changed |= strcmp(new, t->password) != 0;
	t->password = new;
}

static void
new_name(const struct people *all, const char *name)
{
	check_name(name);
	if (team_by_name(all, name))
		fail(EX_DATAERR, "%s: there is a group with that name already",
		    name);
}

void
group_do(const struct request *r)
{
	struct people all;
	struct team *t;
	struct conf c;
	uint32_t gid;

	conf_load(&c, r);
	people_load(&all, r, r->act != SHOW && r->act != NEXT && !r->dry);
	switch (r->act) {
	case NEXT:
		printf("%u\n", next_gid(&all, &c));
		return;
	case SHOW:
		if (r->all) {
			for (size_t i = 0; i < all.teams; i++)
				show(r, &all.team[i]);
			return;
		}
		t = find(&all, r);
		show(r, t ? t : &(struct team){ .name = text("nogroup"),
		    .password = text("*"), .gid = (uint32_t)-1 });
		return;
	case ADD:
		if (!r->name)
			fail(EX_DATAERR, "the group needs a name");
		new_name(&all, r->name);
		gid = r->id ? id_for(&all, r) : next_gid(&all, &c);
		t = team_add(&all, r->name, gid);
		break;
	case DEL:
		t = find(&all, r);
		if (!t->gid)
			fail(EX_DATAERR, "%s is the group of root, and has to "
			    "stay", t->name);
		for (size_t i = 0; i < all.users; i++)
			if (all.user[i].p.gid == t->gid)
				mention("%s is the group of %s, whose files "
				    "belong to nobody's group now", t->name,
				    all.user[i].p.name);
		team_remove(&all, t);
		people_save(&all, r, true);
		note(&c, r, "%s(%u) removed", t->name, t->gid);
		return;
	case MOD:
		t = find(&all, r);
		if (r->new_name && strcmp(r->new_name, t->name)) {
			new_name(&all, r->new_name);
			t->name = text("%s", r->new_name);
			t->changed = true;
		}
		/* With a name or a bare number in front, -g is the new ID. */
		if (r->id && (r->name || r->who) && strcmp(r->id, text("%u",
		    t->gid))) {
			t->gid = id_for(&all, r);
			t->changed = true;
		}
		break;
	case LOCK:
	case UNLOCK:
		return;
	}
	set_members(&all, r, t);
	set_password(r, t);
	if (r->dry) {
		show(r, t);
		return;
	}
	people_save(&all, r, true);
	note(&c, r, "%s(%u)", t->name, t->gid);
}
