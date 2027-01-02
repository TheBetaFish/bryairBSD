/* SPDX-License-Identifier: 0BSD */
/*
 * Sends and gets the packets that keys are agreed on with, for wpa_supplicant. This is what
 * l2_packet.h asks for, straight on top of bpf(4).
 */
#include "includes.h"

#include <sys/ioctl.h>
#include <sys/sysctl.h>
#include <sys/uio.h>

#include <arpa/inet.h>
#include <fcntl.h>

#include <net/bpf.h>
#include <net/if.h>
#include <net/if_dl.h>
#include <net/route.h>
#include <netinet/in.h>
#include <ifaddrs.h>

#include "common.h"
#include "eloop.h"
#include "l2_packet.h"

struct l2_packet_data {
	int fd;
	char name[IFNAMSIZ];
	u8 own[ETH_ALEN];
	int with_header;
	void (*got)(void *ctx, const u8 *from, const u8 *buf, size_t len);
	void *ctx;
	u8 *buf;
	size_t size;
};

/* One read has any number of packets, each with a header of bpf's. */
static void
l2_read(int fd, void *eloop, void *sock)
{
	struct l2_packet_data *l2 = eloop;
	ssize_t n = read(fd, l2->buf, l2->size);

	(void)sock;
	if (n < 0) {
		if (errno == EAGAIN || errno == EINTR)
			return;
		/* The network device is gone, and would be ready to read forever. */
		wpa_printf(MSG_INFO, "l2: %s: %s", l2->name, strerror(errno));
		eloop_unregister_read_sock(fd);
		return;
	}
	for (size_t at = 0; at + sizeof(struct bpf_hdr) <= (size_t)n;) {
		struct bpf_hdr h;
		const u8 *packet;
		size_t skip = l2->with_header ? 0 : sizeof(struct l2_ethhdr);

		os_memcpy(&h, l2->buf + at, sizeof(h));
		if (h.bh_hdrlen + (size_t)h.bh_caplen > (size_t)n - at)
			break;
		packet = l2->buf + at + h.bh_hdrlen;
		at += BPF_WORDALIGN(h.bh_hdrlen + (size_t)h.bh_caplen);
		if (h.bh_caplen >= sizeof(struct l2_ethhdr) &&
		    h.bh_caplen == h.bh_datalen)
			l2->got(l2->ctx, packet + ETH_ALEN, packet + skip,
			    h.bh_caplen - skip);
	}
}

static int
l2_address(struct l2_packet_data *l2)
{
	struct ifaddrs *all, *a;
	int found = 0;

	if (getifaddrs(&all))
		return -1;
	for (a = all; a && !found; a = a->ifa_next)
		if (a->ifa_addr && a->ifa_addr->sa_family == AF_LINK &&
		    !os_strcmp(a->ifa_name, l2->name)) {
			const struct sockaddr_dl *dl = (const void *)a->ifa_addr;

			if (dl->sdl_alen == ETH_ALEN) {
				os_memcpy(l2->own, LLADDR(dl), ETH_ALEN);
				found = 1;
			}
		}
	freeifaddrs(all);
	return found ? 0 : -1;
}

static int
l2_open(struct l2_packet_data *l2, unsigned short protocol)
{
	/* Ethernet with this protocol, whole. Nothing if there's nobody to tell. */
	struct bpf_insn want[] = {
		BPF_STMT(BPF_LD | BPF_H | BPF_ABS, 12),
		BPF_JUMP(BPF_JMP | BPF_JEQ | BPF_K, protocol, 0, 1),
		BPF_STMT(BPF_RET | BPF_K, (u_int)-1),
		BPF_STMT(BPF_RET | BPF_K, 0),
	};
	struct bpf_insn nothing[] = { BPF_STMT(BPF_RET | BPF_K, 0) };
	struct bpf_program filter = { .bf_len = 4, .bf_insns = want };
	struct ifreq r;
	u_int yes = 1, kind = DLT_EN10MB, way = BPF_D_IN, size = 8192;

	if (!l2->got)
		filter = (struct bpf_program){ .bf_len = 1, .bf_insns = nothing };
	l2->fd = open("/dev/bpf", O_RDWR | O_NONBLOCK | O_CLOEXEC);
	if (l2->fd < 0)
		return -1;
	os_memset(&r, 0, sizeof(r));
	os_strlcpy(r.ifr_name, l2->name, sizeof(r.ifr_name));
	/* The filter goes in first, so that nothing else is ever in the buffer. */
	if (ioctl(l2->fd, BIOCSBLEN, &size) || ioctl(l2->fd, BIOCSETF, &filter) ||
	    ioctl(l2->fd, BIOCSETIF, &r) || ioctl(l2->fd, BIOCSDLT, &kind) ||
	    ioctl(l2->fd, BIOCIMMEDIATE, &yes) || ioctl(l2->fd, BIOCSHDRCMPLT, &yes) ||
	    ioctl(l2->fd, BIOCSDIRECTION, &way) || ioctl(l2->fd, BIOCGBLEN, &size))
		return -1;
	l2->size = size;
	l2->buf = os_malloc(size);
	return l2->buf ? 0 : -1;
}

struct l2_packet_data *
l2_packet_init(const char *ifname, const u8 *own_addr, unsigned short protocol,
    void (*rx_callback)(void *ctx, const u8 *src_addr, const u8 *buf, size_t len),
    void *rx_callback_ctx, int l2_hdr)
{
	struct l2_packet_data *l2 = os_zalloc(sizeof(*l2));

	if (!l2)
		return NULL;
	l2->fd = -1;
	l2->with_header = l2_hdr;
	l2->got = rx_callback;
	l2->ctx = rx_callback_ctx;
	os_strlcpy(l2->name, ifname, sizeof(l2->name));
	if (own_addr)
		os_memcpy(l2->own, own_addr, ETH_ALEN);
	else if (l2_address(l2)) {
		wpa_printf(MSG_ERROR, "l2: %s has no address", ifname);
		l2_packet_deinit(l2);
		return NULL;
	}
	if (l2_open(l2, protocol) ||
	    (l2->got && eloop_register_read_sock(l2->fd, l2_read, l2, NULL))) {
		wpa_printf(MSG_ERROR, "l2: %s can't be opened: %s", ifname,
		    strerror(errno));
		l2_packet_deinit(l2);
		return NULL;
	}
	return l2;
}

struct l2_packet_data *
l2_packet_init_bridge(const char *br_ifname, const char *ifname, const u8 *own_addr,
    unsigned short protocol,
    void (*rx_callback)(void *ctx, const u8 *src_addr, const u8 *buf, size_t len),
    void *rx_callback_ctx, int l2_hdr)
{
	(void)ifname;
	return l2_packet_init(br_ifname, own_addr, protocol, rx_callback,
	    rx_callback_ctx, l2_hdr);
}

void
l2_packet_deinit(struct l2_packet_data *l2)
{
	if (!l2)
		return;
	if (l2->fd >= 0) {
		if (l2->got)
			eloop_unregister_read_sock(l2->fd);
		close(l2->fd);
	}
	os_free(l2->buf);
	os_free(l2);
}

int
l2_packet_get_own_addr(struct l2_packet_data *l2, u8 *addr)
{
	os_memcpy(addr, l2->own, ETH_ALEN);
	return 0;
}

int
l2_packet_send(struct l2_packet_data *l2, const u8 *dst_addr, u16 proto, const u8 *buf,
    size_t len)
{
	struct l2_ethhdr h;
	struct iovec parts[2] = { { &h, sizeof(h) }, { __DECONST(u8 *, buf), len } };

	if (l2->with_header)
		return (int)write(l2->fd, buf, len);
	os_memcpy(h.h_dest, dst_addr, ETH_ALEN);
	os_memcpy(h.h_source, l2->own, ETH_ALEN);
	h.h_proto = htons(proto);
	return (int)writev(l2->fd, parts, 2);
}

int
l2_packet_get_ip_addr(struct l2_packet_data *l2, char *buf, size_t len)
{
	struct ifaddrs *all, *a;
	int bad = -1;

	if (getifaddrs(&all))
		return -1;
	for (a = all; a && bad; a = a->ifa_next)
		if (a->ifa_addr && a->ifa_addr->sa_family == AF_INET &&
		    !os_strcmp(a->ifa_name, l2->name)) {
			const struct sockaddr_in *in = (const void *)a->ifa_addr;

			if (inet_ntop(AF_INET, &in->sin_addr, buf, (socklen_t)len))
				bad = 0;
		}
	freeifaddrs(all);
	return bad;
}

void
l2_packet_notify_auth_start(struct l2_packet_data *l2)
{
	/* It's told right away when there is a packet, so it needs no reminder. */
	(void)l2;
}

int
l2_packet_set_packet_filter(struct l2_packet_data *l2, enum l2_packet_filter_type type)
{
	/* These are for sharing a network, which this doesn't do. */
	(void)l2;
	(void)type;
	return -1;
}
