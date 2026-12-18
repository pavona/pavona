# util/verification_reporting/markdown_cleaner_test.py
import unittest
import markdown_cleaner as mc


def run(filter_name, desc, report_path=None):
    filter = [filter_name] if isinstance(filter_name, str) else filter_name
    cleaned_desc = mc.MarkdownCleaner(filter, new_desc_path=report_path).clean(desc)
    return cleaned_desc


class FilterTests(unittest.TestCase):
    def test_whitespace_normalization(self):
        input_desc = "a\t\tb\tc\n   \n d e  \n\n\n"
        expc_out1 = "a  b c\n\n d e\n\n"
        expc_out2 = "a\t\tb\tc\n  \nd e  \n\n\n"
        expc_out3 = "a  b c\n\nd e\n\n"
        self.assertEqual(run("format_desc_whitespace", input_desc), expc_out1)
        self.assertEqual(run("normalize_desc_whitespace", input_desc), expc_out2)
        self.assertEqual(run(["format_desc_whitespace", "normalize_desc_whitespace"],
                             input_desc), expc_out3)

    def test_shared_indent(self):
        input_desc = f"a\n{5 * " "}b\n{10 * " "}c\n{12 * " "}d\n{12 * " "}e\n"
        expc_out = f"a\nb\n{5 * " "}c\n{7 * " "}d\n{7 * " "}e\n"
        self.assertEqual(run("normalize_desc_whitespace", input_desc), expc_out)

    def test_indented_first_line_ignored(self):
        input_desc = f"{10 * " "}a\n{2 * " "}b\n{1 * " "}c"
        expc_out = f"{10 * " "}a\n b\nc"
        self.assertEqual(run("normalize_desc_whitespace", input_desc), expc_out)

    def test_adds_space(self):
            input_desc = "-foo bar\n1.hello world\n"
            expc_out = "- foo bar\n1. hello world\n"
            self.assertEqual(run("add_space_to_bullet", input_desc), expc_out)

    def test_bold_is_not_a_bullet(self):
        input_desc = "**bold** text\n*bullet text"
        expc_out = "**bold** text\n* bullet text"
        self.assertEqual(run("add_space_to_bullet", input_desc), expc_out)

    def test_properly_start_bulleted_paragraph(self):
        input_desc = "Intro\n- a bullet line\n\n"
        expc_out = "Intro\n\n- a bullet line\n\n"
        self.assertEqual(run("properly_start_bulleted_paragraph", input_desc), expc_out)

    def test_properly_end_bulleted_paragraph(self):
        input_desc = "- a bullet line\nNew line\n\n"
        expc_out = "- a bullet line\n\nNew line\n\n"
        self.assertEqual(run("properly_end_bulleted_paragraph", input_desc), expc_out)

    def test_link(self):
            EX_REPORT_DIR = mc.REPO_TOP / "hw/ip/uart/doc/verification_report"
            input_desc = "[x](doc/foo/README.md#s)"
            expc_out = "[x](../../../../../doc/foo/#s)"
            self.assertEqual(run("fix_links", input_desc, EX_REPORT_DIR), expc_out)
            input_desc = "[x](random/foo/README.md#s)"
            expc_out = "[x](random/foo/README.md#s)"
            self.assertEqual(run("fix_links", input_desc, EX_REPORT_DIR), expc_out)
            
if __name__ == "__main__":
    unittest.main()