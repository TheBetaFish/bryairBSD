.include <src.opts.mk>

FILES=		dot.login_conf dot.profile dot.shrc
.if ${MK_TCSH} != "no"
FILES+=		dot.cshrc dot.login
.endif
.if ${MK_MAIL} != "no"
FILES+=		dot.mailrc dot.mail_aliases
.endif
FILESDIR=	${SHAREDIR}/skel
FILESMODE=	0644
FILESMODE_dot.mail_aliases=	0600

.include <bsd.prog.mk>
