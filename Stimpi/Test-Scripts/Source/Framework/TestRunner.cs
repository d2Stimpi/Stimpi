using System;
using System.Collections.Generic;
using System.Linq;
using System.Reflection;

namespace StimpiTest
{
    /// <summary>
    /// Marks a test. The method has to be public static void, without parameters.
    /// </summary>
    [AttributeUsage(AttributeTargets.Method)]
    public class TestAttribute : Attribute { }

    /// <summary>
    /// Called from C++, see Testing/src/Scripting/CSharpTests.cpp
    /// </summary>
    internal static class TestRunner
    {
        // Includes methods that can't be run, so that a wrong declaration is reported and not skipped
        private const BindingFlags AllMethods = BindingFlags.Public | BindingFlags.NonPublic
            | BindingFlags.Static | BindingFlags.Instance | BindingFlags.DeclaredOnly;

        private static IEnumerable<MethodInfo> GetTests()
        {
            return typeof(TestRunner).Assembly.GetTypes()
                .SelectMany(type => type.GetMethods(AllMethods))
                .Where(method => method.IsDefined(typeof(TestAttribute), false));
        }

        private static string GetName(MethodInfo method)
        {
            return $"{method.DeclaringType.Name}.{method.Name}";
        }

        // One "Class.Method" per line
        public static string GetTestNames()
        {
            return string.Join("\n", GetTests().Select(GetName));
        }

        // Returns an empty string if the test passed, otherwise the reason it failed
        public static string Run(string name)
        {
            MethodInfo[] methods = GetTests().Where(method => GetName(method) == name).ToArray();
            if (methods.Length != 1)
                return $"Found {methods.Length} tests named {name}, expected 1";

            MethodInfo test = methods[0];
            if (!test.IsStatic || !test.IsPublic || test.ReturnType != typeof(void) || test.GetParameters().Length != 0)
                return $"{name} has to be public static void, without parameters";

            try
            {
                test.Invoke(null, null);
            }
            catch (TargetInvocationException e) when (e.InnerException is AssertException)
            {
                return e.InnerException.Message;
            }
            catch (TargetInvocationException e)
            {
                return $"Unhandled exception: {e.InnerException}";
            }

            return "";
        }
    }
}
