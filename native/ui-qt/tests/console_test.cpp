//---------------------------------------------------------------------------
// The texts of the console (consoletext.h).
//---------------------------------------------------------------------------
#undef NDEBUG
#include <cassert>
#include <cstdio>
#include "../consoletext.h"

int main()
{
  using namespace console;
  // remembered
  for (const char * c : { "ls -la", "cd /var/www", "grep -u name file", "curl -u me http://x", "tar -czf a.tgz .", "mysql -u root db", "SITE CHMOD 644 a", "chown a:b f", "scp a host:dir", "git log -p" })
    if (!forHistory(c)) { printf("not remembered: %s\n", c); return 1; }
  // not remembered: a password in it, or a blank before it
  for (const char * c : { "", "  ", " ls", "PASS x", "SITE PSWD a b", "ACCT x", "passwd", "sshpass -p x ssh h", "PGPASSWORD=x psql", "PWD=x; y", "curl -u me:x http://h", "curl --user me:x h", "wget ftp://me:x@h/f",
                          "mysql -uroot -px db", "mysqldump -px db", "redis-cli -a x", "export API_KEY=x", "echo SECRET", "curl -H 'Authorization: Basic x' h", "TOKEN=x y", "openssl rsa -passin pass:x" })
    if (forHistory(c)) { printf("remembered: %s\n", c); return 1; }
  // text, whatever it is
  assert(printable("plain\ttext \xC3\xB1 \xE6\x97\xA5") == QString("plain\ttext \xC3\xB1 \xE6\x97\xA5"));
  assert(printable("\x1b[31mred\x07") == QString("\xE2\x90\x9B[31mred\xE2\x90\x87") && printable("a\rb\r\r") == QString("a\xE2\x90\x8D" "b") && printable(QString(QChar(0))) == QString(QChar(0x2400)));
  for (int c : { 0x7F, 0x85, 0x9B, 0x200E, 0x200F, 0x2028, 0x2029, 0x202A, 0x202E, 0x2066, 0x2069, 0x061C, 0xFEFF }) assert(!printable(QString("a") + QChar(c) + "b").contains(QChar(c)) && printable(QString("a") + QChar(c) + "b").size() == 3);
  // one word
  assert(quoted("file.txt") == "file.txt" && quoted("a b") == "'a b'" && quoted("it's") == "'it'\\''s'" && quoted("$(x)") == "'$(x)'" && quoted("-rf") == "./-rf" && quoted("- x") == "'./- x'" && quoted("~") == "'~'"
         && quoted("a\nb") == "'a\nb'" && quoted("a\n") == "'a\n'" && quoted("") == "''" && quoted("\xC3\xB1.txt") == QString("\xC3\xB1.txt") && quoted("a;b") == "'a;b'" && quoted("*") == "'*'");
  puts("console texts: ok");
}
