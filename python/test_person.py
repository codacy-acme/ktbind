import unittest
from person import Person

class Testing(unittest.TestCase):
    def test_string(self):
        a = 'some'
        b = 'some'
        self.assertEqual(a, b)

    def test_boolean(self):
        a = True
        b = True
        self.assertEqual(a, b)

    def test_person(self):
        person = Person()
        person.set_name('yay')
        self.assertEqual(person.get_name(0), 'yay')

    def test_person2(self):
        person = Person()
        person.set_name('yay2')
        self.assertEqual(person.get_name(0), 'yay2')

    def test_count(self):
        person = Person()
        before = person.count()
        person.set_name('counted')
        self.assertEqual(person.count(), before + 1)

if __name__ == '__main__':
    unittest.main()
