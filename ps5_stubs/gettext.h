#ifndef _PS5_GETTEXT_H
#define _PS5_GETTEXT_H

#define gettext(Msgid) ((char *) (Msgid))
#define dgettext(Domainname, Msgid) ((char *) (Msgid))
#define dcgettext(Domainname, Msgid, Category) ((char *) (Msgid))
#define ngettext(Msgid1, Msgid2, N) ((N) == 1 ? (char *) (Msgid1) : (char *) (Msgid2))
#define dngettext(Domainname, Msgid1, Msgid2, N) ((N) == 1 ? (char *) (Msgid1) : (char *) (Msgid2))
#define dcngettext(Domainname, Msgid1, Msgid2, N, Category) ((N) == 1 ? (char *) (Msgid1) : (char *) (Msgid2))
#define textdomain(Domainname) ((char *) (Domainname))
#define bindtextdomain(Domainname, Dirname) ((char *) (Dirname))
#define bind_textdomain_codeset(Domainname, Codeset) ((char *) (Codeset))
#define N_(String) (String)

#endif

#ifndef dpgettext_expr
#define dpgettext_expr(Domainname, Context, Msgid) ((char *) (Msgid))
#endif
